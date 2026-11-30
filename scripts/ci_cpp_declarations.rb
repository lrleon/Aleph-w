#!/usr/bin/env ruby
# frozen_string_literal: true

# The declarations of a C++ header, for the header docstring coverage gate.
#
# It reads the header as tokens and statements, not line by line: at namespace
# and class scope it gathers each statement up to its ";" or to the "{" of its
# body, tells the declarations of functions, classes, structs, unions and
# concepts from the rest, and keeps the lines of each signature, from its
# template header, requires clause or attributes to just before its body; the
# bodies are skipped by matching braces. A constructor's initializers are not
# part of the signature. A definition outside its class is not a declaration.
# It has no symbol table, so "Type f(a, b);" is read as a function even if a
# and b are variables.
module CppDeclarations
  # column is where a ";" or a "}" is in its line; leads, whether no ";", "{"
  # or "}" is right before the token on its line
  Token = Struct.new(:text, :line, :column, :leads)

  # start_line and end_line bound the signature; close_line and close_column
  # are those of the ";" or the "}" that ends the declaration, right after
  # which a "///<" or "/**<" is its own; close_column is nil when none can be.
  # leads tells whether a comment above may be its own, since nothing is
  # declared before it on its line; comment_from is the line from which a
  # comment inside the statement may be; counted is false for "= default" and
  # "= delete", which Doxygen reports but the gate does not count
  Declaration = Struct.new(:kind, :name, :start_line, :end_line, :close_line, :close_column,
                           :leads, :comment_from, :name_line, :public, :counted,
                           keyword_init: true) do
    def type?
      TYPE_KINDS.include?(kind)
    end
  end

  TYPE_KINDS = %w[class struct union concept].freeze
  MULTI_CHARACTER = %w[<=> >>= <<= :: -> == != <= += -= *= /= %= &= |= ^= << && ||].freeze
  # one byte, or a whole UTF-8 character
  CHARACTER = /\G(?:[\xC0-\xFF][\x80-\xBF]*|.)/mn
  SPECIFIERS = %w[inline constexpr consteval constinit static virtual explicit friend extern
                  export mutable thread_local register volatile typename].freeze
  NOT_NAMES = %w[void int char bool float double long short unsigned signed auto const return
                 if for while switch catch class struct union enum].freeze
  # A "(" after one of these does not open the parameter list
  NOT_PARAMETERS = %w[decltype __attribute__ __declspec alignas explicit requires noexcept
                      sizeof alignof throw __typeof__ static_assert].freeze
  CLOSERS = { '(' => ')', '[' => ']', '{' => '}' }.freeze
  MACRO_NAME = /\A_*[A-Z][A-Z0-9_]{2,}\z/
  # What may follow a call that goes on, as "NAME(x)" does in the signature
  # of a function named in capitals
  GOES_ON = %w[; ( { : noexcept override final -> = , ) && || and or ? + - . requires try].freeze
  # Doxygen commands that group or hide code and document nothing
  STRUCTURAL = /[@\\](?:cond|endcond|name|addtogroup|defgroup|ingroup|weakgroup)\b[^\n]*|[@\\][{}]/
  # Commands that send a comment elsewhere, so that Doxygen documents nothing
  # below it: "\overload" followed by anything on its line, "\fn" and the like.
  # A command of a type may name the declaration itself
  ELSEWHERE = /[@\\](?:fn|file|page|mainpage|dir|example|def|var|typedef|enum|namespace)\b|[@\\]overload[ \t]+\S/
  NAMED_TYPE = /[@\\](?:class|struct|union|concept)[ \t]+([\w:]+)/
  # A preprocessor line, to the newline that ends it. A backslash joins the next
  # line to it, and a block comment or a raw literal may span lines; "//"
  # comments and the other literals open neither
  DIRECTIVE = %r{\G(?:
      /\*.*?\*/
    | //(?:\\[\ \t\r]*\n|[^\n])*+
    | (?:u8|u|U|L)?R"([^\s()\\]{0,16})\(.*?\)\1"
    | [A-Za-z_]\w*+                  # so that the quote of u8'a' opens a literal
    | \d(?:[\w.]|'(?=\w))*+          # a number, with its digit separators
    | "(?:\\[\ \t\r]*\n|\\.|[^"\\\n])*+"?
    | '(?:\\[\ \t\r]*\n|\\.|[^'\\\n])*+'?
    | \\[\ \t\r]*\n
    | [^\w\n/"'\\]++
    | [/\\]
  )*+}mnx
  # A backslash that joins the next line to its own, which the compiler removes
  SPLICE = /\G\\[ \t\r]*\n/n
  # A word that starts an expression, never the declaration of a parameter
  EXPRESSION_WORDS = %w[true false nullptr sizeof alignof new typeid noexcept requires
                        static_cast dynamic_cast reinterpret_cast const_cast].freeze
  LITERAL_PREFIXES = %w[u8 u U L].freeze

  module_function

  # The tokens of a header. The scan goes over its bytes: in a UTF-8 string with
  # a character that is not ASCII, Ruby finds a position by reading from the
  # start, which made the scan of such a header quadratic
  def tokens(source)
    bytes = source.b
    list = []
    line = 1
    i = 0
    length = bytes.length
    line_start = true
    while i < length
      c = bytes[i]
      if c == "\n"
        line += 1
        i += 1
        line_start = true
        next
      end
      if c.match?(/\s/)
        i += 1
        next
      end
      if c == '\\' && (splice = SPLICE.match(bytes, i))
        line += 1
        i = splice.end(0)
        next
      end
      # a preprocessor line or a "//" comment, with the lines joined to it
      if line_start && c == '#'
        directive = DIRECTIVE.match(bytes, i)
        line += directive[0].count("\n")
        i = directive.end(0)
        next
      end
      if bytes[i, 2] == '//'
        i, joined = end_of_logical_line(bytes, i)
        line += joined
        next
      end
      # a block comment counts as a space: a "#" after it still starts its line
      if bytes[i, 2] == '/*'
        close = (bytes.index('*/', i + 2) || length - 2) + 2
        line += bytes[i...close].count("\n")
        i = close
        next
      end
      line_start = false
      if (raw = /\G(?:u8|u|U|L)?R"([^\s()\\]{0,16})\(/.match(bytes, i))
        finish = (bytes.index(')'.b + raw[1] + '"', raw.end(0)) || length) + raw[1].length + 2
        list << Token.new('"', line)
        line += bytes[i...finish].count("\n")
        i = finish
      elsif c == '"' || c == "'"
        j = i + 1
        while j < length && bytes[j] != c && bytes[j] != "\n"
          # an escape takes two characters, three before a CRLF line end
          j += bytes[j] == '\\' ? (bytes[j + 1] == "\r" ? 3 : 2) : 1
        end
        list << Token.new('"', line)
        line += bytes[i...j].count("\n") # a literal that a backslash continues
        i = bytes[j] == c ? j + 1 : j # the end of an unterminated one stays
      elsif (word = /\G(?:[A-Za-z_]\w*|\d(?:[\w.]|'(?=\w))*)/.match(bytes, i))
        list << Token.new(as_text(word[0]), line)
        i = word.end(0)
      else
        operator = MULTI_CHARACTER.find { |o| bytes[i, o.length] == o } || CHARACTER.match(bytes, i)[0]
        column = (column_of(bytes, i) if operator == ';' || operator == '}')
        list << Token.new(as_text(operator), line, column)
        i += operator.bytesize
      end
    end
    list.each_with_index do |t, k|
      t.leads = k.zero? || list[k - 1].line != t.line || !%w[; { }].include?(list[k - 1].text)
    end
  end

  def as_text(bytes)
    bytes.dup.force_encoding(Encoding::UTF_8)
  end

  # The column of byte i, in characters
  def column_of(bytes, i)
    start = (bytes.rindex("\n", i) || -1) + 1
    as_text(bytes.byteslice(start, i - start)).length
  end

  # [the index of the newline that ends the line from i, the number of lines
  # that backslashes join to it]
  def end_of_logical_line(source, i)
    joined = 0
    loop do
      eol = source.index("\n", i) || source.length
      return [eol, joined] unless eol < source.length && source[i...eol].rstrip.end_with?('\\')

      joined += 1
      i = eol + 1
    end
  end

  def identifier?(text)
    !text.nil? && text.match?(/\A[A-Za-z_]\w*\z/)
  end

  # The index of the token that closes the bracket opened at i
  def closing(list, i)
    depth = 0
    (i...list.size).each do |j|
      depth += 1 if CLOSERS.key?(list[j].text)
      depth -= 1 if CLOSERS.value?(list[j].text)
      return j if depth.zero?
    end
    list.size - 1
  end

  # The index after the ">" that closes the "<" at i
  def past_angles(list, i)
    depth = 0
    j = i
    while j < list.size
      text = list[j].text
      if CLOSERS.key?(text)
        j = closing(list, j)
      elsif text == '<'
        depth += 1
      elsif text == '>'
        depth -= 1
        return j + 1 if depth.zero?
      end
      j += 1
    end
    j
  end

  def past_constraint(list, i)
    loop do
      case list[i]&.text
      when '('
        i = closing(list, i) + 1
      when 'requires' # a requires expression
        i += 1
        i = closing(list, i) + 1 if list[i]&.text == '('
        i = closing(list, i) + 1 if list[i]&.text == '{'
      else
        i += 1 if list[i]&.text == '!'
        i += 2 while identifier?(list[i]&.text) && list[i + 1]&.text == '::'
        i += 1
        i = past_angles(list, i) if list[i]&.text == '<'
      end
      return i unless %w[&& || and or].include?(list[i]&.text)

      i += 1
    end
  end

  # The statement without its template headers, attributes and requires clause
  def strip_prefix(statement)
    i = 0
    loop do
      text = statement[i]&.text
      if text == 'template' && statement[i + 1]&.text == '<'
        i = past_angles(statement, i + 1)
      elsif text == '[' && statement[i + 1]&.text == '['
        i = closing(statement, i) + 1
      elsif text == 'requires'
        i = past_constraint(statement, i + 1)
      else
        return statement[i..] || []
      end
    end
  end

  # The first word after the specifiers and attributes
  def keyword(core)
    i = 0
    loop do
      text = core[i]&.text
      if SPECIFIERS.include?(text) || text == '"'
        i += 1
        i = closing(core, i) + 1 if text == 'explicit' && core[i]&.text == '('
      elsif %w[alignas __declspec __attribute__].include?(text)
        i = closing(core, i + 1) + 1
      elsif text == '[' && core[i + 1]&.text == '['
        i = closing(core, i) + 1
      else
        return text
      end
    end
  end

  # [open, close, name, name_index] of the parameter list, or nil
  def parameter_list(core)
    angles = 0
    i = 0
    while i < core.size
      text = core[i].text
      return operator_parameters(core, i) if text == 'operator'

      if text == '<' && i.positive? && identifier?(core[i - 1].text)
        angles += 1
      elsif text == '>' && angles.positive?
        angles -= 1
      elsif text == '=' && angles.zero?
        return nil # an initializer
      elsif text == '[' || text == '{'
        i = closing(core, i)
      elsif text == '('
        previous = i.positive? ? core[i - 1].text : nil
        unless angles.positive? || NOT_PARAMETERS.include?(previous)
          return [i + 3, closing(core, i + 3), core[i + 1].text, i + 1] if parenthesized_name?(core, i)

          return grouped?(core, i) ? grouped_parameters(core, i) : named_parameters(core, i)
        end

        i = closing(core, i)
      end
      i += 1
    end
    nil
  end

  # Whether the "(" at open only encloses the name of a function, as in
  # "T (max)(T, T)", written so against a macro of that name; not as in
  # "MACRO(x)(y)", after the name of a macro
  def parenthesized_name?(core, open)
    open.positive? && identifier?(core[open + 1]&.text) && core[open + 2]&.text == ')' &&
      core[open + 3]&.text == '(' && !core[open - 1].text.match?(MACRO_NAME)
  end

  # Whether the "(" at open groups a declarator, as "(*p)" or "(C::*p)", which
  # no parameter list can start with
  def grouped?(core, open)
    first, second, third = core[(open + 1), 3].map(&:text)
    %w[* & &&].include?(first) || (second == '::' && third == '*')
  end

  # The parameter list of a function that returns a pointer or a reference to a
  # function or an array, as "int (*f(int))(char)"; nil for a variable, as
  # "int (*p)(int)"
  def grouped_parameters(core, open)
    j = open + 1
    j += 1 while core[j] && (%w[* & && :: const volatile].include?(core[j].text) || core[j + 1]&.text == '::')
    return nil unless identifier?(core[j]&.text) && core[j + 1]&.text == '('

    [j + 1, closing(core, j + 1), core[j].text, j]
  end

  def operator_parameters(core, at)
    j = at + 1
    if %w[( \[].include?(core[j]&.text) && core[j + 1]&.text == CLOSERS[core[j].text]
      symbol = core[j].text + core[j + 1].text
      j += 2
    else
      symbol = +''
      while j < core.size && core[j].text != '('
        symbol << core[j].text
        j += 1
      end
    end
    return nil unless core[j]&.text == '('

    [j, closing(core, j), "operator#{symbol}", at]
  end

  def named_parameters(core, open)
    k = open - 1
    if k >= 0 && core[k].text == '>' # f<int>( : the name before the "<"
      depth = 0
      while k.positive?
        depth += 1 if core[k].text == '>'
        depth -= 1 if core[k].text == '<'
        k -= 1
        break if depth.zero?
      end
    end
    name = k >= 0 ? core[k].text : nil
    return nil unless identifier?(name) && !NOT_NAMES.include?(name)

    if k.positive? && core[k - 1].text == '~'
      name = "~#{name}"
      k -= 1
    end
    [open, closing(core, open), name, k]
  end

  # Whether the parameter list is that of a declaration of a function
  def function_declaration?(core, list, scope)
    open, close, name, at = list
    return false if at.positive? && core[at - 1].text == '::' # defined outside its class
    return false if open + 1 < close && !starts_parameter?(core, open + 1) # a variable
    return true if name.start_with?('operator', '~') || name == scope[:name]

    before = core[0...at].map(&:text) - SPECIFIERS
    before.shift if before.first == '"' # the literal of extern "C"
    !before.empty? # a macro call has no return type
  end

  # Whether a parameter may start with the token at i: a word of a type, also one
  # spelled with a universal character name, "::", an attribute or "...";
  # anything else starts the initializer of a variable
  def starts_parameter?(core, i)
    text = core[i].text
    following = core[i + 1]&.text
    case text
    when '[' then following == '['
    when '.' then following == '.'
    when '::' then true
    when '\\' then following.to_s.match?(/\A(?:u\h{4}|U\h{8})/)
    else
      return true unless text.ascii_only? # a name that is not in ASCII

      identifier?(text) && !EXPRESSION_WORDS.include?(text) &&
        !(LITERAL_PREFIXES.include?(text) && following == '"')
    end
  end

  # Whether the declaration is "= default" or "= delete"
  def defaulted_or_deleted?(core, close)
    rest = core[(close + 1)..] || []
    equals = rest.index { |t| t.text == '=' }
    !equals.nil? && %w[default delete].include?(rest[equals + 1]&.text)
  end

  # The index in core of the ":" that starts a constructor's initializers
  def initializers_at(core, close)
    i = close + 1
    while i < core.size
      return i if core[i].text == ':'

      i = closing(core, i) if CLOSERS.key?(core[i].text)
      i += 1
    end
    nil
  end

  def requires_expression?(statement)
    return true if statement.last&.text == 'requires'
    return false unless statement.last&.text == ')'

    depth = 0
    (statement.size - 1).downto(0) do |k|
      depth += 1 if statement[k].text == ')'
      depth -= 1 if statement[k].text == '('
      return k > 1 && statement[k - 1].text == 'requires' && operand?(statement, k - 1) if depth.zero?
    end
    false
  end

  # Whether the "requires" at k is an operand, so that "requires (...)" starts
  # an expression rather than the clause of a declaration, as in
  # "f() const requires (cond) {": an operand follows another "requires", an
  # operator, or the "<" or "," of template arguments; "&&" is one unless it
  # qualifies the function before the clause
  def operand?(statement, k)
    previous = statement[k - 1].text
    return !ref_qualifier?(statement[0...(k - 1)]) if previous == '&&'

    %w[requires || or and < ,].include?(previous)
  end

  # Whether a "&&" after these tokens qualifies the function that they declare
  def ref_qualifier?(before)
    before = before[0...-1] while %w[const volatile].include?(before.last&.text)
    list = parameter_list(before)
    !list.nil? && list[1] == before.size - 1
  end

  # What the "{" after the statement opens; :skip is part of the statement
  def brace_kind(statement)
    return :skip if statement.empty?

    texts = statement.map(&:text)
    return :namespace if texts.first == 'namespace' || texts.first(2) == %w[inline namespace]
    return :namespace if texts == ['extern', '"']
    return :skip if requires_expression?(statement)

    core = strip_prefix(statement)
    core = core.drop(1) if core.first&.text == 'typedef' # the body may be a type's
    word = keyword(core)
    return :skip if %w[enum concept].include?(word)

    list = parameter_list(core)
    return :class if %w[class struct union].include?(word) && list.nil?
    return :skip if list.nil?
    # the braces of an initializer in a constructor's list
    return :skip if initializers_at(core, list[1]) &&
                    (identifier?(core.last.text) || core.last.text == '>')

    :function
  end

  def class_name(core, at)
    name = nil
    i = at + 1
    while i < core.size
      text = core[i].text
      break if %w[: <].include?(text)

      if text == '[' || text == '('
        i = closing(core, i)
      elsif identifier?(text) && text != 'final' && text != 'alignas'
        name = text
      end
      i += 1
    end
    name
  end

  def visible?(scope)
    scope[:visible] && (scope[:kind] != :class || scope[:access] == 'public')
  end

  def declaration(kind, name, statement, last, close, name_line, scope, counted: true)
    Declaration.new(kind: kind, name: name, start_line: statement.first.line, end_line: last.line,
                    close_line: close.line, close_column: close.column, leads: statement.first.leads,
                    comment_from: statement.first.line, name_line: name_line, public: visible?(scope),
                    counted: counted)
  end

  # The index of the "}" that ends the definition whose body closes at i: after
  # it, those of the handlers of a function-try-block
  def past_handlers(list, i)
    while list[i + 1]&.text == 'catch' && list[i + 2]&.text == '('
      body = closing(list, i + 2) + 1
      break unless list[body]&.text == '{'

      i = closing(list, body)
    end
    i
  end

  # The token that ends a declaration whose body closes at i: a ";" right after
  def ending(list, i)
    list[i + 1]&.text == ';' ? list[i + 1] : list[i]
  end

  # The function that the statement declares, or nil; semicolon is nil for a
  # definition, which close ends
  def function_in(statement, scope, semicolon, close)
    core = strip_prefix(statement)
    list = parameter_list(core)
    return nil unless list && function_declaration?(core, list, scope)

    unless semicolon
      initializers = initializers_at(core, list[1])
      signature = initializers ? core[0...initializers] : core
      # the "try" of a function-try-block starts its body
      last = signature.last.text == 'try' ? signature[-2] : signature.last
    end
    kind = scope[:kind] == :class ? 'method' : 'function'
    declaration(kind, list[2], statement, semicolon || last, close, core[list[3]].line, scope,
                counted: !defaulted_or_deleted?(core, list[1]))
  end

  # The commas after i that no bracket nor angle encloses
  def top_level_commas(core, i)
    commas = []
    while (i += 1) < core.size
      case core[i].text
      when '(', '[', '{' then i = closing(core, i)
      when '<' then i = past_angles(core, i) - 1 if identifier?(core[i - 1].text)
      when ',' then commas << i
      end
    end
    commas
  end

  # [tokens, the "," before, the "," after] of the statement, or of each of its
  # declarators when it has more than one, as "int f(), *g(long);": each of
  # the ones after the first after what precedes the first name
  def declarators(statement)
    core = strip_prefix(statement)
    list = parameter_list(core)
    commas = list ? top_level_commas(core, list[1]) : []
    return [[statement, nil, nil]] if commas.empty?

    offset = statement.size - core.size
    # all that precedes the first name, but not the "(" around it; a "*" or
    # "(*" of its declarator that remains does not keep the next parameter list
    # from being found
    name_at = list[3]
    name_at -= 1 if core[name_at + 1]&.text == ')'
    type = statement[0...(offset + name_at)]
    at = commas.map { |c| c + offset }
    later = at.zip(at.drop(1)).map do |from, to|
      [type + statement[(from + 1)...(to || statement.size)], statement[from], to && statement[to]]
    end
    [[statement[0...at.first], nil, statement[at.first]]] + later
  end

  # The functions that a statement ending in ";" declares: a comment above may
  # only be that of the first, and one after the ";" that of the last
  def functions_in(statement, semicolon, scope)
    found = declarators(statement).map do |tokens, before, after|
      function_in(tokens, scope, after || semicolon, semicolon)&.tap do |d|
        d.close_column = nil if after
        d.leads, d.comment_from = false, before.line if before
      end
    end
    found.first ? found.compact : [] # as "int x(1), y(a);", which declares variables
  end

  # The declarations that a statement ending in ";" makes
  def finish(statement, semicolon, scope)
    core = strip_prefix(statement)
    return [] if core.empty?

    word = keyword(core)
    return [] if %w[using typedef static_assert namespace asm template].include?(word)

    if word == 'concept'
      at = core.index { |t| t.text == 'concept' }
      return [declaration('concept', core[at + 1].text, statement, semicolon, semicolon,
                          core[at].line, scope)]
    end
    return [] if %w[class struct union enum].include?(word) && parameter_list(core).nil?

    functions_in(statement, semicolon, scope)
  end

  # Whether the statement is a call to a macro that ends with no ";", since
  # following does not go on with it
  def ended_macro_call?(statement, following)
    statement.size > 2 && statement[0].text.match?(MACRO_NAME) && statement[1].text == '(' &&
      closing(statement, 1) == statement.size - 1 && !GOES_ON.include?(following.text)
  end

  # The declarations of a header, public or not, in order
  def parse(source)
    list = tokens(source)
    found = []
    scopes = [{ kind: :namespace, visible: true, access: 'public', name: nil }]
    statement = []
    depth = 0
    i = 0
    while i < list.size
      token = list[i]
      statement = [] if depth.zero? && ended_macro_call?(statement, token)
      case token.text
      when '(', '['
        depth += 1
        statement << token
      when ')', ']'
        depth -= 1 if depth.positive?
        statement << token
      when '{'
        case depth.positive? ? :skip : brace_kind(statement)
        when :namespace
          scopes << { kind: :namespace, visible: visible?(scopes.last), access: 'public', name: nil }
          statement = []
        when :class
          core = strip_prefix(statement)
          at = core.index { |t| %w[class struct union].include?(t.text) }
          name = class_name(core, at)
          if name
            found << declaration(core[at].text, name, statement, statement.last,
                                 ending(list, closing(list, i)), core[at].line, scopes.last)
          end
          scopes << { kind: :class, visible: visible?(scopes.last), name: name,
                      access: core[at].text == 'class' ? 'private' : 'public' }
          statement = []
        when :function
          body_end = past_handlers(list, closing(list, i))
          found << function_in(statement, scopes.last, nil, ending(list, body_end))
          i = body_end
          statement = []
        else
          j = closing(list, i)
          statement.concat(list[i..j])
          i = j
        end
      when '}'
        scopes.pop if scopes.size > 1
        statement = []
        depth = 0
      when ':'
        if depth.zero? && scopes.last[:kind] == :class && statement.size == 1 &&
           %w[public private protected].include?(statement[0].text)
          scopes.last[:access] = statement[0].text
          statement = []
        else
          statement << token
        end
      when ';'
        if depth.zero?
          found.concat(finish(statement, token, scopes.last)) unless statement.empty?
          statement = []
        else
          statement << token
        end
      else
        statement << token
      end
      i += 1
    end
    found.compact
  end

  # The lines of the comment that ends at index i (0-based), going up, if it
  # is a Doxygen comment that does not belong to the line before; else nil
  def doc_comment_ending_at(lines, i)
    stripped = lines[i].strip
    if stripped.start_with?('///', '//!')
      return nil if stripped.match?(%r{\A//[/!]<})

      first = i
      first -= 1 while first.positive? && lines[first - 1].strip.match?(%r{\A//[/!](?!<)})
      return lines[first..i]
    end
    return nil unless stripped.end_with?('*/')

    first = i
    first -= 1 while first >= 0 && !lines[first].include?('/*')
    return nil unless first >= 0 && lines[first].strip.match?(%r{\A/\*[*!](?!<)})

    lines[first..i]
  end

  # Whether the comment documents the declaration of that name below it
  def documents?(comment, name)
    return false if comment.nil?

    text = comment.join("\n")
    text = text[%r{\A\s*/\*.*?\*/}m] || text # what follows a block comment is code
    text = text.gsub(%r{/\*[*!]<?|\*/|^\s*//[/!]<?|^\s*\*}, '')
    other_type = text.scan(NAMED_TYPE).any? { |(type)| type.split('::').last != name }
    return false if other_type || text.match?(ELSEWHERE)

    !text.gsub(STRUCTURAL, '').strip.empty?
  end

  # The lines of the "///<" or "/**<" comment right after the ";" or "}" at
  # column of line i, with those that go on, or nil: those of a block, up to
  # the line with its "*/", where documents? cuts it
  def trailing_comment(lines, i, column)
    first = lines[i].to_s[(column + 1)..].to_s[%r{\A\s*(//[/!]<.*|/\*[*!]<.*)}, 1]
    return nil unless first

    comment = [first]
    if first.start_with?('/*')
      comment << lines[i += 1] until comment.last.include?('*/') || i + 1 >= lines.size
      return comment
    end

    comment << lines[i] while lines[i += 1].to_s.strip.match?(%r{\A//[/!]<})
    comment
  end

  # Whether the text documents a declaration that Doxygen does not report: a
  # Doxygen comment right before its signature or between its template header
  # and its name, or a trailing one after the ";" or "}" that ends it
  def documented_by_text?(lines, found)
    trailing = found.close_column && trailing_comment(lines, found.close_line - 1, found.close_column)
    return true if documents?(trailing, found.name)

    start = found.comment_from - 1
    if found.leads && lines[start].to_s.strip.match?(%r{\A/\*[*!](?!<)})
      finish = start
      finish += 1 while finish < lines.size - 1 && !lines[finish].include?('*/')
      return true if documents?(lines[start..finish], found.name)
    end
    (start...(found.name_line - 1)).each do |k|
      next unless lines[k].strip.match?(%r{(?:\A(?://[/!])|\*/\z)})
      return true if documents?(doc_comment_ending_at(lines, k), found.name)
    end
    return false unless found.leads

    above = start - 1
    above -= 1 while above >= 0 && lines[above].strip.empty?
    above >= 0 && documents?(doc_comment_ending_at(lines, above), found.name)
  end
end
