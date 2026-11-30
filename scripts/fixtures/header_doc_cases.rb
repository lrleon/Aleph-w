# frozen_string_literal: true

# The matrix of the header docstring coverage gate. Each case is a header, the
# lines that a change adds, and what the gate must count in it: [group, name,
# documented?], where group is :fn or :type. The expected answers follow the
# rules below; whether a comment documents a declaration is what Doxygen
# publishes (checked with Doxygen 1.9.8).
#
# Counted: the public functions, methods, constructors, destructors,
# operators, classes, structs, unions and concepts, also in detail namespaces,
# whose signature, from the template header, requires clause or attributes to
# just before the body, has an added line. Pure virtual functions count;
# "= default" and "= delete" do not, nor do definitions of functions declared
# elsewhere. Members of non-public sections or of non-public nested classes
# are not public. A concept's requires expression is part of its signature.
module HeaderDocCases
  Case = Struct.new(:category, :text, :added, :expected, keyword_init: true)

  # A layout is a list of [line, role]; roles: :sig, :brace, :body and :close
  LAYOUTS = {
    'prototype' => [['int FN(int x);', :sig]],
    'brace on the same line (K&R)' => [['int FN(int x) {', :sig], ['  return x;', :body], ['}', :close]],
    'brace on the next line' => [['int FN(int x)', :sig], ['{', :brace], ['  return x;', :body], ['}', :close]],
    'one line' => [['int FN(int x) { return x; }', :sig]],
    'split parameters' => [['int FN(int x,', :sig], ['       int y)', :sig], ['{', :brace],
                           ['  return x + y;', :body], ['}', :close]],
    'split template header' => [['template <typename T,', :sig], ['          class U = int>', :sig],
                                ['void FN(T, U)', :sig], ['{', :brace], ['}', :close]],
    'requires clause in parentheses' => [['template <typename T>', :sig], ['  requires (sizeof(T) > 1 and', :sig],
                                         ['            sizeof(T) < 8)', :sig], ['void FN(T)', :sig],
                                         ['{', :brace], ['}', :close]],
    'requires expression' => [['template <typename T>', :sig], ['  requires requires(T t) { t.size(); }', :sig],
                              ['void FN(T)', :sig], ['{', :brace], ['}', :close]],
    'trailing requires clause' => [['template <typename T>', :sig], ['void FN(T)', :sig],
                                   ['  requires (sizeof(T) > 1)', :sig], ['{', :brace], ['}', :close]],
    'trailing requires clause before the brace' => [['template <typename T>', :sig],
                                                    ['void FN(T) requires (sizeof(T) > 1) {', :sig], ['}', :close]],
    'attribute on its own line' => [['[[nodiscard]]', :sig], ['inline int FN()', :sig], ['{', :brace],
                                    ['  return 1;', :body], ['}', :close]],
    'split noexcept' => [['int FN(int x) noexcept(noexcept(', :sig], ['    int(x)))', :sig],
                         ['{', :brace], ['  return x;', :body], ['}', :close]],
    'trailing return type' => [['auto FN(int x)', :sig], ['  -> int', :sig], ['{', :brace],
                               ['  return x;', :body], ['}', :close]],
    'default arguments' => [['int FN(int x = 0,', :sig], ['       const char *s = "{(;")', :sig],
                            ['{', :brace], ['  return x;', :body], ['}', :close]],
    'return type on its own line' => [['static inline', :sig], ['unsigned long FN()', :sig], ['{', :brace],
                                      ['  return 0;', :body], ['}', :close]],
    'body with calls' => [['void FN(int x)', :sig], ['{', :brace], ['  if (x > 0) { g(x); }', :body],
                          ['  auto h = [](int y) { return y; };', :body],
                          ['  for (int i = 0; i < x; ++i) { h(i); }', :body], ['}', :close]]
  }.freeze

  TEMPLATE_LAYOUTS = ['split template header', 'requires clause in parentheses', 'requires expression',
                      'trailing requires clause', 'trailing requires clause before the brace'].freeze

  # A documentation form: [lines before, text after the last :sig line, documented?]
  DOCS = {
    'no comment' => [[], '', false],
    '/** */' => [['/** @brief Doc. */'], '', true],
    '///' => [['/// Doc.'], '', true],
    'multi-line block' => [['/** @brief Doc.', ' *', ' *  More.', ' */'], '', true],
    '//!' => [['//! Doc.'], '', true],
    # Doxygen takes a trailing ///< for the declaration after its ";" or its
    # closing "}"; before the body, after the parameters or a trailing return
    # type it does not (it documents the last parameter, or nothing), but
    # after noexcept or const it does
    'trailing ///< on the signature' => [[], ' ///< Doc.', :if_ends],
    'trailing ///< after the closing brace' => [[], :after_close, true],
    '// is not Doxygen' => [['// not a doc'], '', false],
    '/* */ is not Doxygen' => [['/* not a doc */'], '', false],
    '/** */ and a blank line' => [['/** @brief Doc. */', ''], '', true],
    'trailing ///< of the previous declaration' => [['int w_prev_ID = 0; ///< about w_prev'], '', false],
    'two-line trailing ///< of the previous one' => [['int w_prev_ID = 0; ///< about w_prev,',
                                                     '                             ///< continued'], '', false]
  }.freeze

  PUBLIC_CONTEXTS = ['namespace', 'detail namespace', 'public in a class', 'struct', 'public nested class',
                     'extern "C"'].freeze
  CONTEXTS = {
    'namespace' => ->(d, _) { ['namespace Aleph', '{', *d, '}'] },
    'detail namespace' => ->(d, _) { ['namespace Aleph', '{', 'namespace x_detail', '{', *d, '}', '}'] },
    'public in a class' => lambda { |d, id|
      ['namespace Aleph', '{', '/** @brief W. */', "class W_#{id}", '{', 'public:', *d, '};', '}']
    },
    'struct' => ->(d, id) { ['namespace Aleph', '{', '/** @brief W. */', "struct W_#{id}", '{', *d, '};', '}'] },
    'public nested class' => lambda { |d, id|
      ['namespace Aleph', '{', '/** @brief W. */', "class W_#{id}", '{', 'public:', '/** @brief W. */',
       "class W_in_#{id}", '{', 'public:', *d, '};', '};', '}']
    },
    'extern "C"' => ->(d, _) { ['extern "C"', '{', *d, '}'] },
    'private by default' => lambda { |d, id|
      ['namespace Aleph', '{', '/** @brief W. */', "class W_#{id}", '{', *d, '};', '}']
    },
    'protected' => lambda { |d, id|
      ['namespace Aleph', '{', '/** @brief W. */', "class W_#{id}", '{', 'protected:', *d, '};', '}']
    },
    # the nested class is not named W_, so that the tests see it if it is counted
    'private nested class' => lambda { |d, id|
      ['namespace Aleph', '{', '/** @brief W. */', "class W_#{id}", '{', 'private:', '/** @brief W. */',
       "struct Hidden_#{id}", '{', *d, '};', '};', '}']
    }
  }.freeze

  module_function

  # One header; returns its text and the line numbers of each role
  def build(layout, doc, context, id)
    before, trailing, = DOCS.fetch(doc)
    last_sig = layout.rindex { |_, r| r == :sig }
    close = layout.rindex { |_, r| r == :close }
    declaration = layout.each_with_index.map do |(line, role), i|
      line = line.gsub('FN', "f_#{id}")
      if trailing == :after_close
        line += ' ///< Doc.' if i == close
      elsif i == last_sig
        line += trailing
      end
      [line, role]
    end
    tagged = before.map { |l| [l.gsub('ID', id.to_s), :doc] } + declaration
    lines = CONTEXTS.fetch(context).call(tagged.map(&:first), id)
    offset = lines.index(tagged.first.first)
    roles = Hash.new { |h, k| h[k] = [] }
    tagged.each_with_index { |(_, role), i| roles[role] << offset + i + 1 }
    ["#{lines.join("\n")}\n", roles]
  end

  # Every layout, with every form of documentation, in every context
  def layout_cases
    id = 0
    LAYOUTS.flat_map do |layout_name, layout|
      DOCS.keys.product(CONTEXTS.keys).filter_map do |doc, context|
        next if context == 'extern "C"' && TEMPLATE_LAYOUTS.include?(layout_name)
        next if DOCS[doc][1] == :after_close && layout.none? { |_, r| r == :close }

        id += 1
        documented = DOCS[doc][2]
        if documented == :if_ends
          documented = layout.reverse.find { |_, r| r == :sig }.first.end_with?(';', '}') ||
                       layout_name == 'split noexcept' # its last line closes a noexcept
        end
        Case.new(category: "layout x documentation x context: #{layout_name} | #{doc} | #{context}",
                 text: build(layout, doc, context, id).first, added: :all,
                 expected: PUBLIC_CONTEXTS.include?(context) ? [[:fn, "f_#{id}", documented]] : [])
      end
    end
  end

  # One line of the signature touches the declaration; the body or the comment
  # alone does not (a lone "{" is not asked either way)
  def touch_cases
    id = 10_000
    LAYOUTS.flat_map do |layout_name, layout|
      next [] if layout.count { |_, r| r == :sig || r == :body } < 2

      text, roles = build(layout, '/** */', 'namespace', id += 1)
      touching = roles[:sig].map do |n|
        Case.new(category: "touches the signature: #{layout_name} line #{n}", text: text,
                 added: [n], expected: [[:fn, "f_#{id}", true]])
      end
      touching + (roles[:body] + roles[:doc]).map do |n|
        Case.new(category: "does not touch the signature: #{layout_name} line #{n}", text: text,
                 added: [n], expected: [])
      end
    end
  end

  def special(category, name, text, expected, added: :all)
    id = (@special_id = (@special_id || 20_000) + 1).to_s
    Case.new(category: "#{category}: #{name}", text: text.gsub('ID', id), added: added,
             expected: expected.map { |g, n, d| [g, n.gsub('ID', id), d] })
  end

  def in_class(body)
    "namespace Aleph\n{\n/** @brief K. */\nclass K_ID\n{\npublic:\n#{body}\n};\n}\n"
  end

  def in_namespace(body)
    "namespace Aleph\n{\n#{body}\n}\n"
  end

  def kind_cases
    k = lambda do |name, body, expected|
      special('kind of declaration', name, in_class(body), [[:type, 'K_ID', true], *expected])
    end
    n = ->(name, body, expected) { special('kind of declaration', name, in_namespace(body), expected) }
    [
      k.('constructor with initializers', "  K_ID()\n    : a{0},\n      b(1)\n  {\n  }\n  int a, b;",
         [[:fn, 'K_ID', false]]),
      k.('braces in the initializers', "  K_ID(int x)\n    : first{x},\n      second{x}\n  {\n  }\n  int first, second;",
         [[:fn, 'K_ID', false]]),
      k.('destructor', "  ~K_ID()\n  {\n  }", [[:fn, '~K_ID', false]]),
      k.('operator==', "  bool operator==(const K_ID &o) const noexcept\n  {\n    return true;\n  }",
         [[:fn, 'operator==', false]]),
      k.('operator()', "  int operator()(int x) const\n  {\n    return x;\n  }", [[:fn, 'operator()', false]]),
      k.('operator bool', "  explicit operator bool() const\n  {\n    return true;\n  }",
         [[:fn, 'operatorbool', false]]),
      k.('operator[]', "  int &operator[](unsigned long i)\n  {\n    return v[i];\n  }\n  int v[4];",
         [[:fn, 'operator[]', false]]),
      k.('operator<=>', "  auto operator<=>(const K_ID &) const\n  {\n    return 0;\n  }",
         [[:fn, 'operator<=>', false]]),
      k.('operator<', "  bool operator<(const K_ID &) const\n  {\n    return false;\n  }",
         [[:fn, 'operator<', false]]),
      k.('operator>>=', "  K_ID &operator>>=(int)\n  {\n    return *this;\n  }", [[:fn, 'operator>>=', false]]),
      k.('static member function', "  static K_ID make()\n  {\n    return {};\n  }", [[:fn, 'make', false]]),
      k.('pure virtual', '  virtual void run() = 0;', [[:fn, 'run', false]]),
      k.('= default and = delete',
         "  K_ID() = default;\n  K_ID(const K_ID &) = delete;\n  K_ID &operator=(const K_ID &) = delete;", []),
      k.('friend defined in the class',
         "  friend bool equals(const K_ID &a, const K_ID &b)\n  {\n    return true;\n  }",
         [[:fn, 'equals', false]]),
      k.('friend class', '  friend class Other_ID;', []),
      k.('explicit(condition)', "  explicit(sizeof(int) > 1) K_ID(int x)\n  {\n  }", [[:fn, 'K_ID', false]]),
      k.('member initialized by a call', "  unsigned long n = size_of_it();\n  void (*callback)(int);", []),
      n.('decltype(auto)', "decltype(auto) pass_ID(int &x)\n{\n  return x;\n}", [[:fn, 'pass_ID', false]]),
      n.('__attribute__', "__attribute__((unused)) static void quiet_ID()\n{\n}", [[:fn, 'quiet_ID', false]]),
      n.('function specialization', "template <>\nvoid spec_ID<int>(int)\n{\n}", [[:fn, 'spec_ID', false]]),
      n.('std::function returned', "std::function<void(int)> make_ID()\n{\n  return {};\n}",
         [[:fn, 'make_ID', false]]),
      n.('trailing ///< of a parameter', "void takes_ID(int x, ///< the x\n              int y)\n{\n}",
         [[:fn, 'takes_ID', false]]),
      n.('comment between the template header and the name',
         "template <typename T>\n/** @brief Doc. */\nvoid between_ID(T)\n{\n}", [[:fn, 'between_ID', true]]),
      n.('a group opener documents nothing', "/** @{ */\nvoid grouped_ID();\n/** @} */",
         [[:fn, 'grouped_ID', false]]),
      n.('an override needs its own documentation',
         "struct B_ID\n{\n  /** @brief D. */\n  virtual void run_ID();\n};\n/// Doc.\nstruct D_ID : B_ID\n" \
         "{\n  void run_ID() override;\n};",
         [[:type, 'B_ID', false], [:fn, 'run_ID', true], [:type, 'D_ID', true], [:fn, 'run_ID', false]]),
      n.('undocumented class', "class T_ID\n{\n};", [[:type, 'T_ID', false]]),
      n.('struct with bases on two lines',
         "/// Doc.\nstruct T_ID : public Base<int>,\n              public Other\n{\n};", [[:type, 'T_ID', true]]),
      n.('class template', "template <typename T>\nclass T_ID\n{\n};", [[:type, 'T_ID', false]]),
      n.('concept', "template <typename T>\nconcept C_ID = requires(T t) { t.size(); };", [[:type, 'C_ID', false]]),
      # Doxygen skips the plain comment; judging by the text would not, so this
      # case needs the entry of Doxygen to match the specialization
      special('kind of declaration', 'specialization with "::" in its arguments',
              "namespace Aleph\n{\nstruct X_ID {};\n}\n/** @brief Doc. */\n// A plain comment.\ntemplate <>\n" \
              "struct std::hash<Aleph::X_ID>\n{\n};\n", [[:type, 'X_ID', false], [:type, 'hash', true]])
    ]
  end

  def negative_cases
    n = lambda do |name, body, expected = []|
      special('not a declaration', name, in_namespace(body), expected)
    end
    [
      n.('multi-line macro', "#define ALEPH_ID(x)   \\\n  void x()             \\\n  {                    \\\n  }"),
      n.('commented code', "// void gone_ID();\n/* int also_ID(int)\n{\n} */"),
      n.('code inside a string', 'inline const char *s_ID = "void f() {";'),
      n.('variable initialized by a call', 'inline const int v_ID = compute(3);'),
      n.('variable with a literal in parentheses', 'inline std::string s_ID("abc");'),
      n.('function pointers and aliases',
         "using Fn_ID = void (*)(int);\ntypedef void (*Fn2_ID)(int);\nextern void (*hook_ID)(int);"),
      n.('static_assert', 'static_assert(sizeof(int) >= 2, "x");'),
      n.('explicit instantiation', "template class Foo_ID<int>;\nextern template void g_ID<int>(int);"),
      n.('forward declarations', "class X_ID;\nstruct Y_ID;\ntemplate <class T> class Z_ID;"),
      n.('enumerators with calls', 'enum class E_ID { A = f(1), B };'),
      n.('variable with braces', 'inline std::array<int, 2> a_ID{f(1), 2};'),
      n.('lambda in a variable', 'inline auto l_ID = [](int x) { return x; };'),
      n.('definition outside its class', "template <typename T>\nvoid Holder_ID<T>::run()\n{\n}"),
      n.('digit separators', "inline constexpr long big_ID = 1'000'000;\nvoid after_ID()\n{\n}",
         [[:fn, 'after_ID', false]]),
      # with a single one, a reader that takes it for a quote loses the ";"
      n.('a single digit separator', "inline constexpr long one_ID = 1'000;\nvoid after_one_ID()\n{\n}",
         [[:fn, 'after_one_ID', false]]),
      n.('raw string', "inline const char *r_ID = R\"x(void f() { )x\";\nvoid after_ID()\n{\n}",
         [[:fn, 'after_ID', false]])
    ]
  end

  # The lines of a constructor's initializers are not its signature; a trailing
  # requires expression over several lines is
  def signature_cases
    constructor = "  /** @brief Doc. */\n  K_ID(int x)\n    : first{x},\n      second(x)\n  {\n  }\n  int first, second;"
    trailing = "template <typename T>\nvoid constrained_ID(T t) requires requires {\n    t.size();\n  }\n{\n}"
    touch = lambda do |category, name, text, line, expected|
      special(category, name, text, expected, added: [line])
    end
    [
      touch.('touches the signature', 'a constructor', in_class(constructor), 8, [[:fn, 'K_ID', true]]),
      touch.('does not touch the signature', 'the first initializer', in_class(constructor), 9, []),
      touch.('does not touch the signature', 'the second initializer', in_class(constructor), 10, []),
      touch.('touches the signature', 'a trailing requires expression', in_namespace(trailing), 5,
             [[:fn, 'constrained_ID', false]])
    ]
  end

  # Found by comparing analyzers on the whole library and on merged pull
  # requests, and the declarations that Doxygen does not report
  def real_code_cases
    twice = "/** @brief Doc. */\nint twice_ID(int x);\n\nint twice_ID(const int x)\n{\n  return 2 * x;\n}"
    concept = "/// Doc.\ntemplate <class T>\nconcept Eq_ID = requires(const T &x)\n{\n  { x == x };\n};"
    overload = lambda do |argument|
      "/** @brief Doc. */\nint find_ID(int key);\n\n/// \\overload#{argument}\nint find_ID(long key);"
    end
    dropped = ->(comment) { "#ifdef ALEPH_NEVER_DEFINED_ID\n#{comment}\nvoid dropped_ID(int);\n#endif" }
    r = lambda do |name, body, expected, added: :all|
      special('found in real code', name, in_namespace(body), expected, added: added)
    end
    [
      r.('definition of a function already declared', twice, [[:fn, 'twice_ID', true]]),
      r.('only the definition is touched', twice, [], added: [6]),
      r.('the requires expression of a concept', concept, [[:type, 'Eq_ID', true]], added: [7]),
      # each overload touched alone: the two have the same name
      r.('\overload with a signature documents the other one', overload.(' find_ID(int key)'),
         [[:fn, 'find_ID', true]], added: [4]),
      r.('\overload with a signature documents nothing below', overload.(' find_ID(int key)'),
         [[:fn, 'find_ID', false]], added: [7]),
      r.('\overload with words documents nothing below', overload.(' For long keys.'),
         [[:fn, 'find_ID', false]], added: [7]),
      r.('\overload without one documents its own', overload.(''),
         [[:fn, 'find_ID', true], [:fn, 'find_ID', true]]),
      r.('dropped by the preprocessor, with @cond only', dropped.('/// @cond INTERNAL'),
         [[:fn, 'dropped_ID', false]]),
      r.('dropped by the preprocessor, documented', dropped.('/** @brief Doc. */'),
         [[:fn, 'dropped_ID', true]]),
      r.('dropped by the preprocessor, trailing comments',
         "#ifdef ALEPH_NEVER_DEFINED_ID\nvoid before_ID(int x) ///< about x\n{\n}\n" \
         "void after_ID(int x); ///< Doc.\n#endif",
         [[:fn, 'before_ID', false], [:fn, 'after_ID', true]])
    ]
  end

  # Lines that a backslash joins, declarators in parentheses, declarations that
  # share a line, and comments that Doxygen attributes elsewhere
  def edge_cases
    touched = lambda do |name, text, line, expected|
      special('touches the signature', name, text, expected, added: [line])
    end
    k = ->(name, body, expected) { special('kind of declaration', name, in_namespace(body), expected) }
    n = ->(name, body) { special('not a declaration', name, in_namespace(body), []) }
    # in code that the preprocessor drops, Doxygen reports nothing
    t = lambda do |name, body, expected|
      special('found in real code', "judged by the text: #{name}",
              in_namespace("#ifdef ALEPH_NEVER_DEFINED_ID\n#{body}\n#endif"), expected)
    end
    f = ->(comment, documented) { ["#{comment}\nvoid dropped_ID(long);", [[:fn, 'dropped_ID', documented]]] }
    literal = in_namespace("inline const char *s_ID = \"one \\\ntwo\";\nvoid after_ID();")
    twin = ->(documented) { [[:fn, 'twin_ID', documented]] }
    joined = in_namespace("#define TWICE_ID(x) \\\n  ((x) * 2)\n// goes \\\non\nvoid after_ID();")
    [
      touched.('after a macro and a comment continued by backslashes', joined, 7, [[:fn, 'after_ID', false]]),
      touched.('after a literal continued by a backslash', literal, 5, [[:fn, 'after_ID', false]]),
      touched.('after a continued literal with CRLF line ends', literal.gsub("\n", "\r\n"), 5,
               [[:fn, 'after_ID', false]]),
      touched.('after an apostrophe in a disabled block', in_namespace("#if 0\ndon't\n#endif\nvoid after_ID();"),
               6, [[:fn, 'after_ID', false]]),
      # only the second signature goes on to the next line, which alone is touched
      touched.('the second of two overloads on one line, undocumented',
               in_namespace("/** @brief Doc. */\nvoid twin_ID(int); void twin_ID(double\n  x);"), 5, twin.(false)),
      touched.('the second of two overloads on one line, documented',
               in_namespace("void twin_ID(int); /** @brief Doc. */ void twin_ID(double\n  x);"), 4, twin.(true)),
      k.('two overloads on one line, the first documented',
         "/** @brief Doc. */\nvoid pair_ID(int); void pair_ID(double);",
         [[:fn, 'pair_ID', true], [:fn, 'pair_ID', false]]),
      k.('extern "C" without a block',
         "extern \"C\" int api_ID();\nextern \"C\" inline void body_ID() {}\n/** @brief Doc. */\n" \
         'extern "C" int doc_ID();',
         [[:fn, 'api_ID', false], [:fn, 'body_ID', false], [:fn, 'doc_ID', true]]),
      k.('functions that return a pointer or a reference',
         "int (*factory_ID())(int);\nvoid (*signal_ID(int sig, void (*handler)(int)))(int);\n" \
         "int (&array_ID())[3];\nint (Widget_ID::*member_ID())(int);\n" \
         "int (*const chooser_ID())(int)\n{\n  return nullptr;\n}",
         %w[factory_ID signal_ID array_ID member_ID chooser_ID].map { |name| [:fn, name, false] }),
      n.('pointers to functions with a class result',
         "class F_ID;\nextern const F_ID (*cb_ID)(int);\nstatic F_ID (*const cb2_ID)(int) = nullptr;\n" \
         "const F_ID (*handlers_ID[4])(int);\nint (F_ID::*method_ID)(int);"),
      n.('extern "C" macro call', 'extern "C" DECLARE_ID(int);'),
      n.('a "//" comment continued by a backslash', "// void gone_ID(); \\\nvoid also_gone_ID();"),
      t.('\overload with a signature', *f.('/// \\overload dropped_ID(int)', false)),
      t.('\overload with words', *f.('/// \\overload For long keys.', false)),
      t.('@overload with a name, in a block', *f.('/** @overload dropped_ID */', false)),
      t.('\overload alone', *f.('/// \\overload', true)),
      t.('@overload alone before its text', *f.("/** @overload\n *\n *  For long keys.\n */", true)),
      t.('\fn of another function', *f.('/// \\fn void other_ID(int)', false)),
      t.('@file', *f.("/** @file x.H\n *  @brief The file. */", false)),
      t.('@class of the class itself', "/** @class Own_ID\n *  @brief Doc. */\nclass Own_ID\n{\n};",
         [[:type, 'Own_ID', true]]),
      t.('@class of another class', "/** @class Other_ID */\nclass Mine_ID\n{\n};", [[:type, 'Mine_ID', false]]),
      t.('trailing ///< after two declarations', 'void first_ID(); void second_ID(); ///< Doc.',
         [[:fn, 'first_ID', false], [:fn, 'second_ID', true]]),
      t.('trailing ///< after the ";" of a class', 'struct T_ID {}; ///< Doc.', [[:type, 'T_ID', true]]),
      t.('trailing ///< after a body and a ";"', 'void b_ID() {}; ///< Doc.', [[:fn, 'b_ID', true]]),
      t.('an empty trailing ///<', 'void e_ID(); ///<', [[:fn, 'e_ID', false]]),
      t.('trailing ///< with the @class of another', 'void o_ID(); ///< @class Other_ID', [[:fn, 'o_ID', false]]),
      t.('trailing /**< */', 'void c_ID(); /**< Doc. */', [[:fn, 'c_ID', true]]),
      t.('an empty trailing /**< */', 'void d_ID(); /**< */', [[:fn, 'd_ID', false]]),
      t.('an empty /** */ before the code of its line', '/** */ void a6_ID();', [[:fn, 'a6_ID', false]]),
      t.('an empty trailing /**< that closes before code', "void a7_ID(); /**<\n*/ int b7_ID();",
         [[:fn, 'a7_ID', false], [:fn, 'b7_ID', false]]),
      t.('an empty trailing /**< between two declarations', 'void a8_ID(); /**< */ int b8_ID();',
         [[:fn, 'a8_ID', false], [:fn, 'b8_ID', false]]),
      t.('a trailing /**< between two declarations', 'void a9_ID(); /**< Doc. */ int b9_ID();',
         [[:fn, 'a9_ID', true], [:fn, 'b9_ID', false]]),
      t.('an empty trailing /**< before code with a note', "void c4_ID(); /**<\n*/ int d4_ID(); /* note */",
         [[:fn, 'c4_ID', false], [:fn, 'd4_ID', false]]),
      t.('a /// comment that mentions "*/"', "/// */ closes a block.\nvoid c5_ID();", [[:fn, 'c5_ID', true]]),
      t.('a trailing ///< that mentions ";"', 'void f6_ID(); ///< A; B.', [[:fn, 'f6_ID', true]]),
      t.('a trailing ///< after a body', 'void h6_ID() {} ///< Doc.', [[:fn, 'h6_ID', true]]),
      t.('a trailing ///< after text beyond ASCII', 'void i6_ID(const char *s = "ñ→é"); ///< Doc.',
         [[:fn, 'i6_ID', true]]),
      t.('a trailing ///< that goes on', "void g_ID(); ///<\n             ///< Doc.", [[:fn, 'g_ID', true]]),
      t.('a trailing /**< over two lines', "void h_ID(); /**<\n               Doc. */", [[:fn, 'h_ID', true]]),
      t.('a comment above two declarations of a line', "/// Doc.\nvoid l1_ID(); void l2_ID();",
         [[:fn, 'l1_ID', true], [:fn, 'l2_ID', false]]),
      t.('a /** */ on the line of two declarations', '/** Doc. */ void l3_ID(); void l4_ID();',
         [[:fn, 'l3_ID', true], [:fn, 'l4_ID', false]]),
      t.('a comment above a class of one line', "/// Doc.\nstruct L_ID { void m_ID(); };",
         [[:type, 'L_ID', true], [:fn, 'm_ID', false]]),
      t.('a comment above an access label and a method', "struct B_ID {\n  /// Doc.\n  public: void n_ID();\n};",
         [[:type, 'B_ID', false], [:fn, 'n_ID', true]]),
      t.('a comment above two declarators', "/// Doc.\nint s1_ID(), s2_ID();",
         [[:fn, 's1_ID', true], [:fn, 's2_ID', false]]),
      t.('a comment before the second declarator', "int s3_ID(),\n    /** Doc. */\n    s4_ID();",
         [[:fn, 's3_ID', false], [:fn, 's4_ID', true]]),
      k.('several declarators of a statement', 'int v1_ID(), v2_ID();',
         [[:fn, 'v1_ID', false], [:fn, 'v2_ID', false]]),
      k.('several declarators, the comment above for the first', "/// Doc.\nint v3_ID(), v4_ID();",
         [[:fn, 'v3_ID', true], [:fn, 'v4_ID', false]]),
      k.('several declarators, a trailing ///< for the last', 'void v5_ID(), v6_ID(); ///< Doc.',
         [[:fn, 'v5_ID', false], [:fn, 'v6_ID', true]]),
      k.('a trailing ///< for a variable after a function', 'void v7_ID(), *x7_ID; ///< Doc.',
         [[:fn, 'v7_ID', false]]),
      k.('declarators with commas in templates and parameters',
         'std::map<int, int> w1_ID(int a, int b), w2_ID(std::pair<int, int> p);',
         [[:fn, 'w1_ID', false], [:fn, 'w2_ID', false]]),
      k.('pointer and reference declarators, with variables',
         'int *p1_ID(int), &p2_ID(long), p3_ID, p4_ID = make_ID(1, 2);',
         [[:fn, 'p1_ID', false], [:fn, 'p2_ID', false]]),
      k.('qualified declarators and "= delete" in a class',
         "struct Q_ID {\n  void q1_ID() const, q2_ID() noexcept(true);\n  void q3_ID() = delete;\n};",
         [[:type, 'Q_ID', false], [:fn, 'q1_ID', false], [:fn, 'q2_ID', false]]),
      k.('commas in a trailing return type and a requires clause',
         "auto r1_ID() -> std::pair<int, int>;\ntemplate <class T>\n" \
         'void r2_ID(T) requires Both_ID<T, int>;',
         [[:fn, 'r1_ID', false], [:fn, 'r2_ID', false]]),
      t.('a trailing ///< after two declarators', 'void v8_ID(), v9_ID(); ///< Doc.',
         [[:fn, 'v8_ID', false], [:fn, 'v9_ID', true]]),
      t.('a comment of the first declarator only',
         "int\n/** Doc. */\ns5_ID(int),\n    s6_ID(int);",
         [[:fn, 's5_ID', true], [:fn, 's6_ID', false]]),
      t.('a comment above a body and a declaration on its line', "/// Doc.\nvoid a5_ID() {} void b5_ID();",
         [[:fn, 'a5_ID', true], [:fn, 'b5_ID', false]]),
      t.('an empty trailing ///< before the comment of the next',
         "void e2_ID(); ///<\n/// Doc.\nvoid e3_ID();", [[:fn, 'e2_ID', false], [:fn, 'e3_ID', true]]),
      k.('commas inside noexcept, braces, angles and attributes',
         "void z1_ID() noexcept(noexcept(a_ID(), b_ID(a_ID)));\ntemplate <class T>\n" \
         "void z2_ID(T) requires requires(T t) { c_ID(t), d_ID(t); };\ntemplate <class T>\n" \
         "void z3_ID(T) requires Both_ID<T, e_ID(T{})>;\nvoid z4_ID() [[a_ID, f_ID(a_ID)]];",
         [[:fn, 'z1_ID', false], [:fn, 'z2_ID', false], [:fn, 'z3_ID', false], [:fn, 'z4_ID', false]]),
      k.('a function that returns a pointer to function, and another', 'int (*gf_ID())(int), gg_ID();',
         [[:fn, 'gf_ID', false], [:fn, 'gg_ID', false]]),
      n.('variables with direct initializers', 'Foo_ID y1_ID(1), y2_ID(k_ID);'),
      # a "requires (...)" between the parameters and the body is a clause, not
      # the start of a requires expression, whose braces would be the signature
      k.('a trailing requires clause, then another member',
         "template <class U> struct S6_ID {\n" \
         "  void a6_ID() const requires (sizeof(int) > 1)\n  {\n  }\n  void b6_ID();\n};",
         [[:type, 'S6_ID', false], [:fn, 'a6_ID', false], [:fn, 'b6_ID', false]]),
      k.('ref-qualified methods with trailing requires clauses',
         "template <class U> struct S7_ID {\n" \
         "  void a7_ID() && requires (true) {}\n  void c7_ID() const && requires (true) {}\n" \
         "  void b7_ID();\n};",
         [[:type, 'S7_ID', false], [:fn, 'a7_ID', false], [:fn, 'c7_ID', false], [:fn, 'b7_ID', false]]),
      k.('requires expressions in trailing clauses',
         "template <class T>\nvoid a8_ID(T t) requires (sizeof(T) > 1) && requires (T u) { u.x(); }\n{\n}\n" \
         "template <class T>\nvoid b8_ID(T) requires Has_ID<T> || requires (T u) { u.y(); } {}\n" \
         "template <class T>\nvoid c8_ID(T) requires Has_ID<T> or requires (T u) { u.z(); } {}\n" \
         "template <class T>\nvoid d8_ID(T) requires requires (T u) { u.w(); } {}\n" \
         "template <class T>\nvoid e8_ID(T) requires Has_ID<T> and requires (T u) { u.v(); } {}\nvoid f8_ID();",
         %w[a8_ID b8_ID c8_ID d8_ID e8_ID f8_ID].map { |name| [:fn, name, false] }),
      k.('requires expressions as template arguments of a return type',
         "auto a9_ID() -> Tag_ID<requires (int t) { t + 1; }> { return {}; }\n" \
         "auto b9_ID() -> Tag_ID<int, requires (int t) { t + 2; }> { return {}; }\nvoid c9_ID();",
         %w[a9_ID b9_ID c9_ID].map { |name| [:fn, name, false] }),
      k.('a requires expression that initializes a variable',
         "template <class T>\nconstexpr bool has_ID = requires (T t) { t.size(); };\nvoid after9_ID();",
         [[:fn, 'after9_ID', false]]),
      k.('a constructor with a trailing requires clause and initializers',
         "template <class U> struct T9_ID {\n" \
         "  int x;\n  T9_ID() noexcept requires (true) : x(0) {}\n  void i9_ID();\n};",
         [[:type, 'T9_ID', false], [:fn, 'T9_ID', false], [:fn, 'i9_ID', false]]),
      # a requires expression is part of the signature: a change of a line of
      # its braces touches the declaration (the "}" of the expression ends it)
      *{ 'requires' => 'requires', '||' => 'requires Has_ID<T> ||', 'or' => 'requires Has_ID<T> or',
         '&&' => 'requires (sizeof(T) > 1) &&', 'and' => 'requires Has_ID<T> and' }.map do |after, clause|
        touched.("a line of a requires expression after '#{after}'",
                 in_namespace("template <class T>\nvoid a21_ID(T) #{clause} requires (T u) {\n  u.x(); }\n{\n  int y = 0;\n}"),
                 5, [[:fn, 'a21_ID', false]])
      end,
      *{ '<' => 'Tag_ID<', ',' => 'Tag_ID<int,' }.map do |after, type|
        touched.("a line of a requires expression after '#{after}'",
                 in_namespace("auto b21_ID() -> #{type} requires (int t) {\n  t + 1; }>\n{\n  return {};\n}"),
                 4, [[:fn, 'b21_ID', false]])
      end,
      touched.('only the body after a trailing requires clause',
               in_namespace("template <class U> void a10_ID() requires (true)\n{\n  int x = 0;\n}"), 5, []),
      k.('names in parentheses, against macros of those names',
         "int (max11_ID)(int, int);\nstruct L11_ID {\n  static constexpr int (min11_ID)() noexcept { return 0; }\n};\n" \
         'int (m12_ID)(int), n12_ID();',
         [[:fn, 'max11_ID', false], [:type, 'L11_ID', false], [:fn, 'min11_ID', false], [:fn, 'm12_ID', false],
          [:fn, 'n12_ID', false]]),
      # the column of a ";" or a "}" counts characters, not bytes
      t.('non-ASCII text before the ";" and the "}" of trailing comments',
         "/* ñññññññ */ void u1_ID(); ///< Doc.\n/* ñññññññ */ void u2_ID() {} ///< Doc.",
         [[:fn, 'u1_ID', true], [:fn, 'u2_ID', true]]),
      n.('a macro call followed by arguments', 'DECLARE_OP_ID(plus13_ID)(int);'),
      # a call to a macro with no ";", on a line of its own, does not go on
      k.('a macro call with no ";" before declarations',
         "struct M15_ID {\n  DEFINE_CTORS_ID(M15_ID)\n  virtual ~M15_ID();\n  DEFINE_CTORS_ID(M15_ID)\n" \
         "  class Nested15_ID\n  {\n  public:\n    int n15_ID();\n  };\n  DEFINE_CTORS_ID(M15_ID)\n" \
         "  const int &c15_ID() const;\n};",
         [[:type, 'M15_ID', false], [:fn, '~M15_ID', false], [:type, 'Nested15_ID', false],
          [:fn, 'n15_ID', false], [:fn, 'c15_ID', false]]),
      k.('calls to macros named after underscores, with no ";"',
         "__DEFINE_OP_ID(plus20_ID)\n__DEFINE_OP_ID(minus20_ID)\nclass U20_ID { };\nvoid after20_ID();",
         [[:type, 'U20_ID', false], [:fn, 'after20_ID', false]]),
      k.('constructor prototypes of a class named as a macro',
         "struct AB18_ID {\n  AB18_ID(int y);\n  AB18_ID();\n};",
         [[:type, 'AB18_ID', false], [:fn, 'AB18_ID', false], [:fn, 'AB18_ID', false]]),
      k.('a call to a macro before a declaration on its line', 'ALEPH_ALIGNED_ID(16) int a19_ID();',
         [[:fn, 'a19_ID', false]]),
      k.('constructors of a class named as a macro, whose signature goes on',
         "struct AB16_ID {\n  int x;\n  AB16_ID(int y)\n    : x(y) {}\n  AB16_ID()\n  {\n  }\n};",
         [[:type, 'AB16_ID', false], [:fn, 'AB16_ID', false], [:fn, 'AB16_ID', false]]),
      k.('bodies of types declared with typedef',
         "typedef struct Api14_ID { int f14_ID(); } Api14_ID;\ntypedef struct\n{\n  void g14_ID() {}\n} Anon14_ID;\n" \
         "typedef union U14_ID {\n  void h14_ID();\n} U14_ID;\ntypedef enum { E14_ID } Enum14_ID;\nvoid after14_ID();",
         [[:type, 'Api14_ID', false], [:fn, 'f14_ID', false], [:fn, 'g14_ID', false], [:type, 'U14_ID', false],
          [:fn, 'h14_ID', false], [:fn, 'after14_ID', false]]),
      touched.('only the second declarator of a statement', in_namespace("int t1_ID(int a),\n    t2_ID(int b);"),
               4, [[:fn, 't2_ID', false]]),
      # a block comment counts as a space, and one in a directive may go on
      k.('block comments before directives',
         "/* a note */ #define F15_ID 1\n/* a comment\n   of two lines */ #define G15_ID 2\n" \
         "struct Api15_ID\n{\n  void run15_ID();\n};",
         [[:type, 'Api15_ID', false], [:fn, 'run15_ID', false]]),
      touched.('only the class after a comment and a directive',
               in_namespace("/* a note */ #define F16_ID 1\nstruct Api16_ID {};"), 4, [[:type, 'Api16_ID', false]]),
      k.('block comments that go on past their directives',
         "#define A17_ID 1 /* the rest\n  of it: int phantom17_ID(); */\n" \
         "#define Sort17_ID(List) \\\n  /** @brief Sorts.\n   *  @tparam T type (default: int) */ \\\n" \
         "  void sort17_ID(List &c); \\\n  /** @brief Again. */ \\\n  void sort18_ID(List &c);\n" \
         "struct After17_ID {};",
         [[:type, 'After17_ID', false]]),
      k.('a "//" comment in a directive opens no block comment',
         "#define B19_ID 1 // not /* one\nstruct S19_ID {};\n/* a comment */", [[:type, 'S19_ID', false]]),
      k.('literals in directives open no comment',
         "#define C19_ID \"/*\"\n#define D19_ID '/*'\nstruct T19_ID {};\n/* a comment */\n" \
         "#define E19_ID \"x\"\nnamespace N19_ID\n{\nvoid m19_ID();\n}",
         [[:type, 'T19_ID', false], [:fn, 'm19_ID', false]]),
      k.('numbers, literals, slashes and continued lines in directives',
         "#define F19_ID u8'a' + 1'000 /* a\n   comment */\n#define G19_ID '\\'' /* a quote\n */\n" \
         "#define H19_ID (4 / 2) \\\r\n  + 3\nstruct U19_ID {};",
         [[:type, 'U19_ID', false]]),
      # a raw literal in a directive may hold quotes and "/*", and go on to other lines
      k.('raw literals in directives open no comment',
         "#define R62_ID R\"(\"/*)\"\nstruct A62_ID {};\n/* a comment */\n" \
         "#define S62_ID R\"x()\"/*)x\"\nstruct B62_ID {};\n/* a comment */",
         [[:type, 'A62_ID', false], [:type, 'B62_ID', false]]),
      k.('raw literals with a prefix in directives',
         %w[u8R uR UR LR].each_with_index.map do |prefix, n|
           "#define P63#{n}_ID #{prefix}\"(\"/*)\"\nstruct A63#{n}_ID {};\n/* a comment */"
         end.join("\n"),
         (0..3).map { |n| [:type, "A63#{n}_ID", false] }),
      k.('a raw literal of several lines in a directive',
         "#define R64_ID R\"(one\ntwo /* three)\"\nstruct A64_ID {};\n/* a comment */",
         [[:type, 'A64_ID', false]]),
      # the handlers of a function-try-block belong to its body
      k.('the handlers of function-try-blocks',
         "inline void f20_ID() try {} catch (...) {}\nvoid g20_ID();\ninline int h20_ID()\ntry\n{\n  return 1;\n}\n" \
         "catch (const int &)\n{\n  return 2;\n}\ncatch (...)\n{\n  return 3;\n}\n" \
         "auto i20_ID() -> int try { return 1; } catch (...) { return 0; }\n" \
         "template <class T>\nvoid j20_ID(T) requires (sizeof(T) > 1) try {} catch (...) {}\nstruct C20_ID {};",
         %w[f20_ID g20_ID h20_ID i20_ID j20_ID].map { |name| [:fn, name, false] } + [[:type, 'C20_ID', false]]),
      k.('constructors with function-try-blocks, of a class named as a macro',
         "struct S21_ID\n{\n  S21_ID() try : x(0) {} catch (...) {}\n  S21_ID(int) try : x{0} {} catch (...) {}\n" \
         "  void g21_ID();\n  int x;\n};",
         [[:type, 'S21_ID', false], [:fn, 'S21_ID', false], [:fn, 'S21_ID', false], [:fn, 'g21_ID', false]]),
      *{ 'the "try"' => 4, 'a handler' => 8, 'the body of a handler' => 10 }.map do |part, line|
        special('does not touch the signature', "#{part} of a function-try-block",
                in_namespace("int a22_ID()\ntry\n{\n  return 1;\n}\ncatch (...)\n{\n  return 2;\n}"), [],
                added: [line])
      end,
      t.('a trailing ///< after the last handler', "void a23_ID() try {} catch (...) {} ///< Doc.\nvoid b23_ID();",
         [[:fn, 'a23_ID', true], [:fn, 'b23_ID', false]]),
      # a parameter starts with a word of a type, "::", an attribute or "..."
      n.('variables initialized by literals and expressions',
         "bool v24_ID(true);\nbool v25_ID(false);\nint *v26_ID(nullptr);\nunsigned v27_ID(sizeof(int));\n" \
         "unsigned v28_ID(alignof(long));\ndouble v29_ID(.5);\nint v30_ID(+1);\nint v31_ID(-1);\n" \
         "bool v32_ID(!true);\nunsigned v33_ID(~0U);\nint v34_ID((1 + 2) * 3);\nstd::pair<int, int> v35_ID({1, 2});\n" \
         "int v36_ID([] { return 1; }());\nchar v37_ID(u8'a');\nconst wchar_t *v38_ID(L\"x\");\n" \
         "const char16_t *v39_ID(u\"y\");\nconst char32_t *v40_ID(U\"z\");\nint *v41_ID(new int(1));\n" \
         "bool v42_ID(noexcept(0));\nbool v43_ID(requires { 1 + 1; });\n" \
         "const std::type_info &v44_ID(typeid(int));\nint v45_ID(static_cast<int>(1L));\n" \
         "int *v46_ID(reinterpret_cast<int *>(0));\nint *v47_ID(const_cast<int *>(v26_ID));\n" \
         "Base48_ID *v48_ID(dynamic_cast<Base48_ID *>(p48_ID));\nint *v49_ID(&v30_ID);\nint v50_ID(*v26_ID);"),
      k.('parameter lists that no initializer starts',
         "bool p51_ID(bool);\nvoid p52_ID(...);\nvoid p53_ID([[maybe_unused]] int x);\nvoid p54_ID(::size_t n);\n" \
         "void p55_ID(decltype(nullptr) x);\ntemplate <class U>\nvoid p56_ID(U u);\nvoid p57_ID(Ünit_ID x);",
         %w[p51_ID p52_ID p53_ID p54_ID p55_ID p56_ID p57_ID].map { |name| [:fn, name, false] }),
      k.('parameter types spelled with universal character names',
         "void p65_ID(\\u00DCnit_ID x);\nvoid q65_ID(\\U000000DCnit_ID x);\n/** @brief Doc. */\nvoid r65_ID();",
         [[:fn, 'p65_ID', false], [:fn, 'q65_ID', false], [:fn, 'r65_ID', true]]),
      # a backslash at the end of a line joins the next one, as for the compiler
      k.('lines of code joined by a backslash',
         "void s66_ID(\\\n  int x);\nvoid t66_ID(\\\r\n  int x);\nvoid u66_ID(\\ \n  int x);\n" \
         "/** @brief Doc. */\nvoid w66_ID();",
         [[:fn, 's66_ID', false], [:fn, 't66_ID', false], [:fn, 'u66_ID', false], [:fn, 'w66_ID', true]]),
      k.('a line that a backslash joins to a directive',
         "\\\n#define Z67_ID void phantom67_ID();\nstruct A67_ID {};", [[:type, 'A67_ID', false]]),
      k.('an explicit object parameter',
         "struct E58_ID\n{\n  template <class Self>\n  void e58_ID(this Self &&self);\n};",
         [[:type, 'E58_ID', false], [:fn, 'e58_ID', false]]),
      # "= default" and "= delete" are not counted, but Doxygen reports them: the
      # others on their lines pair with their own entries
      k.('a documented "= delete" before an overload on its line',
         '/** @brief Doc. */ void d59_ID(int) = delete; void d59_ID(double);', [[:fn, 'd59_ID', false]]),
      k.('a "= delete" before a documented overload on its line',
         'void d60_ID(int) = delete; /** @brief Doc. */ void d60_ID(double);', [[:fn, 'd60_ID', true]]),
      k.('a documented "= default" constructor before another on its line',
         "struct S61_ID\n{\n  /** @brief Doc. */ S61_ID() = default; explicit S61_ID(int);\n};",
         [[:type, 'S61_ID', false], [:fn, 'S61_ID', false]])
    ]
  end

  def all
    @all ||= layout_cases + touch_cases + kind_cases + negative_cases + signature_cases + real_code_cases +
             edge_cases
  end
end
