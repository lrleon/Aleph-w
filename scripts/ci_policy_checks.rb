#!/usr/bin/env ruby

require 'open3'
require 'pathname'
require 'strscan'
require_relative 'ci_moved_from_check'
begin
  require 'unicode_normalize'
rescue LoadError
  warn '[warn] unicode_normalize extension not available; documentation language check is best-effort.'
end

HEADER_EXTS = %w[.h .H .hpp .hxx .hh].freeze
TEST_EXTS = %w[.cc .cpp .C .cxx].freeze
VENDORED_PATH_PREFIXES = %w[third_party/].freeze

# The standard containers and sorts that Aleph has, which the library uses
# instead (CONTRIBUTING.md, "Coding conventions")
STD_NAMES_WITH_ALEPH_EQUIVALENT = %w[
  vector deque list forward_list map multimap set multiset
  unordered_map unordered_multimap unordered_set unordered_multiset
  queue stack priority_queue sort stable_sort partial_sort
].freeze

# What marks a line that uses one of them to interoperate with the
# standard library (docs/std-vector-whitelist.md)
STD_INTEROP_MARKER = 'std-interop:'.freeze

# The files of the library whose purpose is to interoperate with the
# standard library
STD_INTEROP_FILES = %w[
  ah-convert.H ah-convert-common.H ah-stl-functional.H ah-stl-utils.H
  ah-stl-zip.H ah-uni-functional.H ah-zip.H ah-zip-utils.H
].freeze

# The tests of those files, whose purpose is the same
STD_INTEROP_TEST_FILES = %w[
  Tests/ah-convert.cc Tests/ah_convert_composition_test.cc
  Tests/ah_convert_composition_other.cc Tests/ah-stl-functional_test.cc
  Tests/ah-stl-utils.cc Tests/ah-stl-zip_test.cc Tests/ah-uni-functional_test.cc
  Tests/ah-zip.cc Tests/ah-zip-utils_test.cc
].freeze

# What marks a line whose long is the type that an interface from outside
# the library takes or gives (CONTRIBUTING.md, "Coding conventions")
LONG_INTEROP_MARKER = 'long-interop:'.freeze

# The files of the library whose purpose is such an interface: the C++
# classes of GMP and MPFR, which take and give long
LONG_INTEROP_FILES = %w[gmpfrxx.h].freeze


def vendored_path?(path)
  VENDORED_PATH_PREFIXES.any? { |prefix| path.start_with?(prefix) }
end


def run!(cmd)
  out, err, status = Open3.capture3(*cmd)
  raise "command failed: #{cmd.join(' ')}\n#{err.strip}" unless status.success?
  out
end


def github_event_name
  ENV.fetch('GITHUB_EVENT_NAME', '')
end


def base_ref
  ENV['GITHUB_BASE_REF']
end


def changed_files(base)
  return [] if base.nil? || base.empty?

  run!(['git', 'fetch', '--no-tags', '--prune', 'origin', base])
  out = run!(['git', 'diff', '--name-status', '--diff-filter=ACMR', merge_base(base), 'HEAD'])
  out.lines.map do |line|
    parts = line.strip.split("\t")
    status = parts[0]
    if status.start_with?('R', 'C')
      { status: status[0], old_path: parts[1], path: parts[2] }
    else
      { status: status, old_path: parts[1], path: parts[1] }
    end
  end
end


# The commit that the changes of HEAD start from: the merge base of HEAD and
# origin/base, resolved once, after changed_files() fetches the base. The
# changed files, and what each one had before, come from it, not from the
# tip of the base, which also has what came into the base after it: after
# the fork, for the head of a pull request behind the base, and after the
# event, for the merge that the CI checks out, when the base moved before
# the fetch or the run is a rerun. A test would add the uses that the base
# dropped, and a use added would count those too
def merge_base(base)
  (@merge_bases ||= {})[base] ||= run!(['git', 'merge-base', "origin/#{base}", 'HEAD']).strip
end


def git_show_optional(spec)
  out, err, status = Open3.capture3('git', 'show', spec)
  return out if status.success?
  return nil if err.match?(/exists on disk, but not in|does not exist in/)

  raise "command failed: git show #{spec}\n#{err.strip}"
end


# An identifier: a letter of any script, `_`, `$` (which GCC, Clang and
# MSVC take) or a universal character name (\u00E9, \U000000E9), and
# then those, digits and marks. A word glued to one of them is another
# name: `long\u00E9`, and `long` with the letter that it stands for,
# before or after it, are not the type; and the R at the end of such a
# name does not start a raw literal. The compilers take a few signs more
# into a name (U+203F, U+00B7): after one, a `long` counts once too many
CPP_IDENTIFIER = /(?:[[:alpha:]_$]|\\u\h{4}|\\U\h{8})(?:[[:alnum:]_$\p{M}]|\\u\h{4}|\\U\h{8})*/.freeze

# The code of content, read once: its tokens (identifiers, numbers,
# literals, raw strings included, and single characters, without the
# whitespace and the comments), the line where each one starts, from 0,
# and the comments that // starts, by their line. A line ends at a line
# feed, at a carriage return or at the two together, as GCC and Clang
# read it. A literal is one token, with the line breaks that it has, each
# of them a line feed. The counts take from here what is
# code, what is in the same line and what a comment says, and leave the
# text as it is: a change in a line reaches its literals too, and with
# the delimiter of a raw one changed the lines after it are read as
# another literal. A scanner takes each token whole: walking the text one
# character at a time took minutes on the largest headers.
def cpp_scan(content)
  s = StringScanner.new(content.gsub(/\r\n?/, "\n"))
  tokens = []
  lines = []
  comments = {}
  line = 0
  until s.eos?
    if (blank = s.scan(/\s+/))
      line += blank.count("\n")
      next
    end

    if (comment = s.scan(%r{//[^\n]*}))
      comments[line] = comment
      next
    end

    if s.skip(%r{/\*})
      line += (s.scan_until(%r{\*/}) || s.scan(/.*/m)).count("\n")
      next
    end

    # R"delimiter( ... )delimiter", with its prefix (u8, u, U, L), which
    # is not an identifier: else the literal inside would end at a quote
    token = s.scan(/(?:u8|[uUL])?R"([^\s\\)(]*)\(.*?\)\1"/m)
    # A quoted literal ends at its unescaped quote, with its line, unless
    # a backslash continues it, or with the text. A quote that opens no
    # literal, as the apostrophe in the text of an #error, takes the rest
    # of its line and no more
    if token.nil? && (quote = s.scan(/["']/))
      body = s.scan(quote == '"' ? /(?:[^\\"\n]|\\\n|\\.|\\\z)*/ : /(?:[^\\'\n]|\\\n|\\.|\\\z)*/)
      token = "#{quote}#{body}#{s.scan(quote == '"' ? /"/ : /'/)}"
    end
    token ||= s.scan(CPP_IDENTIFIER) || s.scan(/\d[A-Za-z0-9_'.]*/) || s.getch
    tokens << token
    lines << line
    line += token.count("\n")
  end

  [tokens, lines, comments]
end


# The tokens of the code of content, as cpp_scan() reads them
def cpp_tokens(content)
  cpp_scan(content).first
end


# Those tokens, one per line: the same text for two files with the same
# code. Not to be split again into tokens, as a literal may have line breaks
def cpp_token_stream(content)
  cpp_tokens(content).join("\n")
end


# The lines that a count leaves out: those whose comment has marker and,
# after it, a reason, which has a letter or a digit of any script, as in
# `// std-interop: <why>`. comments are those that // starts in the code,
# by their line, as cpp_scan() gives them: the marker without a reason,
# in a block comment or in a literal leaves nothing out, and neither does
# a literal or a block comment that holds the whole comment
def interop_lines(comments, marker)
  comments.select { |_, comment| comment.match?(/#{Regexp.escape(marker)}.*[[:alnum:]]/) }
end


def header_has_code_changes?(before, path, old_path = nil)
  current = File.read(path)
  previous = git_show_optional("#{before}:#{old_path || path}") || ''
  cpp_token_stream(current) != cpp_token_stream(previous)
end


# Whether path is a file of the library, in the root of the repository,
# that must not add the standard containers and sorts that Aleph has
def std_checked_library_file?(path)
  !path.include?('/') && (HEADER_EXTS + ['.C']).include?(File.extname(path)) &&
    !STD_INTEROP_FILES.include?(path)
end


# Whether path is a test, in Tests/, that must not add them either: the
# tests that a pull request writes use the containers of Aleph too, and
# those that the tests have already do not count (added_std_uses())
def std_checked_test_file?(path)
  path.start_with?('Tests/') && (TEST_EXTS + HEADER_EXTS).include?(File.extname(path)) &&
    !STD_INTEROP_TEST_FILES.include?(path)
end


# How many times the code of content names each of
# STD_NAMES_WITH_ALEPH_EQUIVALENT, without its comments and literals, nor
# the uses whose `std` is in a line that STD_INTEROP_MARKER marks
# (interop_lines())
def std_uses(content)
  tokens, lines, comments = cpp_scan(content)
  marked = interop_lines(comments, STD_INTEROP_MARKER)
  counts = Hash.new(0)
  tokens.each_cons(4).with_index do |(a, b, c, name), i|
    next unless a == 'std' && b == ':' && c == ':' && STD_NAMES_WITH_ALEPH_EQUIVALENT.include?(name)

    counts[name] += 1 unless marked.key?(lines[i])
  end
  counts
end


# The standard containers and sorts that Aleph has and that a file adds,
# with how many: those that its code names more times than before, in the
# revision that the changes start from (merge_base()). Counting by file,
# moving code does not add any
def added_std_uses(before, path, old_path = nil)
  current = std_uses(File.read(path))
  previous = std_uses(git_show_optional("#{before}:#{old_path || path}") || '')
  current.each_with_object({}) do |(name, n), added|
    added[name] = n - previous[name] if n > previous[name]
  end
end


# Whether path is a file of the library, in the root of the repository,
# that must not name the type long more times than it does
def long_checked_library_file?(path)
  !path.include?('/') && (HEADER_EXTS + ['.C']).include?(File.extname(path)) &&
    !LONG_INTEROP_FILES.include?(path)
end


# How many times the code of content names the type long, without its
# comments and literals, nor the lines that LONG_INTEROP_MARKER marks
# (interop_lines()). A long beside another long, as in
# `unsigned long long`, or before double, names another type and does not
# count; that of `unsigned long` and of `long int` does. Only the tokens
# beside each long, and in its line, are looked at, so that the rule can
# only count too many: `long unsigned long`, `double long` and a
# `long long` with a line break between its two words, which nobody writes,
# count as two, one and two. Taking the specifiers of a type together,
# whatever their order and their lines, would join the long that ends a
# `#define` with the type that starts the next line, and count neither
def long_uses(content)
  tokens, lines, comments = cpp_scan(content)
  marked = interop_lines(comments, LONG_INTEROP_MARKER)
  # The token at j, if it is in the line of that at i: the last token of
  # a line and the first one of the next are not beside each other
  beside = ->(i, j) { tokens[j] if j >= 0 && lines[j] == lines[i] }
  tokens.each_index.count do |i|
    tokens[i] == 'long' && !marked.key?(lines[i]) && beside.(i, i + 1) != 'long' &&
      beside.(i, i + 1) != 'double' && beside.(i, i - 1) != 'long'
  end
end


# How many more times than before the code of a file names the type long:
# against the revision that the changes start from (merge_base()), and zero
# if it does not name it more. Counting by file, moving code adds none
def added_long_uses(before, path, old_path = nil)
  current = long_uses(File.read(path))
  previous = long_uses(git_show_optional("#{before}:#{old_path || path}") || '')
  [current - previous, 0].max
end


# A failure for each file of the library among files_details that names
# the type long more times than before. A long has 32 bits on 64-bit
# Windows, where a size_t has 64: a position, an index or a count kept in
# one is wrong there from 2^31 items on
def long_failures(before, files_details)
  files_details.filter_map do |detail|
    path = detail[:path]
    next unless long_checked_library_file?(path) && File.exist?(path)

    added = added_long_uses(before, path, detail[:old_path])
    next if added.zero?

    "#{path} names the type long #{added} more #{added == 1 ? 'time' : 'times'} than before: a long " \
      'has 32 bits on 64-bit Windows, where a container may hold 2^31 items or more; use ' \
      'std::ptrdiff_t for a position or a difference, size_t for a count, and long long or a ' \
      'type of <cstdint> for a number of a given width; or end each line where long is the ' \
      'type that an interface from outside the library takes or gives with ' \
      "`// #{LONG_INTEROP_MARKER} <why>`"
  end
end


# The macros of ah-errors.H that throw an error: each one throws as it is,
# and with _if, _unless, _if_constexpr or _unless_constexpr it throws
# under its condition. A test checks the list against ah-errors.H
ERROR_MACROS = %w[ah_bad_alloc ah_domain_error ah_fatal_error ah_invalid_argument ah_length_error
                  ah_logic_error ah_out_of_range_error ah_overflow_error ah_range_error
                  ah_runtime_error ah_underflow_error].freeze

ERROR_MACRO_WITH_CONDITION = /\A(?:#{ERROR_MACROS.join('|')})_(?:if|unless)(?:_constexpr)?\z/.freeze

# Whether the token at i ends the condition of an if, an attribute such as
# [[unlikely]] and an opening brace aside: in `if (c) { ah_X() ...`, the
# token before ah_X()
def ends_the_condition_of_an_if?(tokens, i)
  i -= 1 if i >= 0 && tokens[i] == '{'
  while i >= 1 && tokens[i] == ']' && tokens[i - 1] == ']'
    i -= 2
    i -= 1 while i >= 1 && !(tokens[i] == '[' && tokens[i - 1] == '[')
    i -= 2
  end
  return false unless i >= 0 && tokens[i] == ')'

  depth = 0
  i.downto(0) do |j|
    depth += 1 if tokens[j] == ')'
    depth -= 1 if tokens[j] == '('
    next unless depth.zero?

    k = j - 1
    k -= 1 if k >= 0 && tokens[k] == 'constexpr'
    return k >= 0 && tokens[k] == 'if' && (k.zero? || tokens[k - 1] != '#') # not an #if
  end
  false
end


# The lines, from 1, where the code of content throws an error of
# ah-errors.H with its condition out of the macro: under an if, as in
# `if (c) ah_domain_error() << ...`, or with a constant one, as in
# `if (c) { ah_domain_error_if(true) << ...; }` or a lone
# `ah_domain_error_if(true)`. The condition goes in the macro,
# `ah_domain_error_if(c) << ...`, and a throw without one is
# `ah_domain_error() << ...`. A macro after something else that the if does
# first, or after an else or a case, has no condition to take
def misplaced_error_conditions(content)
  tokens, lines, = cpp_scan(content)
  tokens.each_index.filter_map do |i|
    t = tokens[i]
    next unless tokens[i + 1] == '('

    constant = t.match?(ERROR_MACRO_WITH_CONDITION) && %w[true false 0 1].include?(tokens[i + 2]) &&
               tokens[i + 3] == ')'
    under_an_if = ERROR_MACROS.include?(t) && tokens[i + 2] == ')' && ends_the_condition_of_an_if?(tokens, i - 1)
    lines[i] + 1 if constant || under_an_if
  end
end


# Whether path is a file of the library, in the root of the repository,
# whose throws are checked: all but ah-errors.H, which defines the macros
def throw_checked_library_file?(path)
  !path.include?('/') && (HEADER_EXTS + ['.C']).include?(File.extname(path)) && path != 'ah-errors.H'
end


# A failure for each file of the library among files_details that throws
# more errors with their condition out of the macro than before, in the
# revision that the changes start from (merge_base()). Counting by file,
# moving code adds none
def throw_failures(before, files_details)
  files_details.filter_map do |detail|
    path = detail[:path]
    next unless throw_checked_library_file?(path) && File.exist?(path)

    current = misplaced_error_conditions(File.read(path))
    previous = misplaced_error_conditions(git_show_optional("#{before}:#{detail[:old_path] || path}") || '')
    added = current.size - previous.size
    next unless added.positive?

    "#{path} throws #{added} more #{added == 1 ? 'error' : 'errors'} than before with the condition " \
      "out of the macro (#{current.size == 1 ? 'line' : 'lines'} #{current.join(', ')}): write `ah_domain_error_if(c) << \"f(): \" << value`, " \
      'not an if around `ah_domain_error()` or `ah_domain_error_if(true)`, and `ah_domain_error()` ' \
      'where there is no condition'
  end
end


# The files of C++, in any folder, whose comparisons of __cplusplus are
# checked: headers and sources
CPLUSPLUS_CHECKED_EXTS = (HEADER_EXTS + %w[.C .cc .cpp .cxx]).freeze

# The lines, from 1, where the code of content compares __cplusplus, as in
# `#if __cplusplus >= 202002L` or `202002L <= __cplusplus`. MSVC keeps
# __cplusplus at 199711L unless it is given /Zc:__cplusplus, so such a test
# gives the same there whatever the standard: a feature-test macro, as
# __cpp_lib_ranges or __cpp_impl_coroutine, says what there is. Asking
# whether __cplusplus is defined, or taking its value, does not compare it.
# The rule is coarse: a `>` that closes a template argument after it counts
def cplusplus_comparisons(content)
  tokens, lines, = cpp_scan(content)
  tokens.each_index.filter_map do |i|
    next unless tokens[i] == '__cplusplus'

    # The parentheses around it do not hide a comparison, as in
    # (__cplusplus) >= 202002L: a and b are the tokens past them
    a = i + 1
    a += 1 while tokens[a] == ')'
    b = i - 1
    b -= 1 while b >= 0 && tokens[b] == '('
    after = %w[< >].include?(tokens[a]) || (%w[= !].include?(tokens[a]) && tokens[a + 1] == '=')
    before = b >= 0 && (%w[< >].include?(tokens[b]) ||
                        (b >= 1 && tokens[b] == '=' && %w[= ! < >].include?(tokens[b - 1])))
    lines[i] + 1 if after || before
  end
end


# A failure for each file of C++ among files_details that compares
# __cplusplus (cplusplus_comparisons()). The repository has none left, so
# there is no count from before: one in a file that a change touches for
# something else fails too
def cplusplus_failures(files_details)
  files_details.filter_map do |detail|
    path = detail[:path]
    next unless CPLUSPLUS_CHECKED_EXTS.include?(File.extname(path)) && !vendored_path?(path) && File.exist?(path)

    found = cplusplus_comparisons(File.read(path))
    next if found.empty?

    "#{path} compares __cplusplus (#{found.size == 1 ? 'line' : 'lines'} #{found.join(', ')}), which MSVC " \
      'keeps at 199711L unless it is given /Zc:__cplusplus: test a feature-test macro instead, as ' \
      '`defined(__cpp_lib_ranges) && __cpp_lib_ranges >= 202106L` or `__cpp_impl_coroutine >= 201902L`'
  end
end


def mit_license_header?(path)
  begin
    head = path.read.lines.first(80)
  rescue StandardError
    return false
  end

  txt = head.join
  required = [
    /Permission is hereby granted/i,
    /The above copyright notice and this permission notice/i,
    /THE SOFTWARE IS PROVIDED "AS IS"/i
  ]

  required.all? { |r| txt.match?(r) }
end


def english_documentation?(path)
  begin
    content = File.read(path)
  rescue StandardError => e
    $stderr.puts "english_documentation?: could not read #{path}: #{e.message}"
    return false
  end
  block_docs = content.scan(%r{/\*[*!].*?\*/}m).join(' ')
  line_docs = content.scan(%r{^\s*(?:///|//!).*$}).join(' ')
  docs = [block_docs, line_docs].reject(&:empty?).join(' ')
  return true if docs.empty?

  # Strip code blocks before scanning for Spanish words to avoid false positives
  # from identifiers or examples inside fenced blocks, @code...@endcode, or
  # inline backtick spans.
  docs_without_code = docs
    .gsub(/```.*?```/m, ' ')
    .gsub(/@code\b.*?@endcode\b/m, ' ')
    .gsub(/`[^`]*`/, ' ')

  # Check for common Spanish words that shouldn't be in English documentation
  # (avoiding very short words or those that overlap with English/technical terms)
  # Note: accented variants are normalized to ASCII during comparison when
  # unicode_normalize is available (best-effort otherwise).
  spanish_words = %w[
    algoritmo biblioteca cabecera funcion parametro retorno estructura
    herencia polimorfismo puntero memoria asignacion busqueda ordenamiento
    grafo nodo arista camino ciclo arbol hoja raiz
    implementacion descripcion ejemplo advertencia opcional requerido
    devuelve booleano entero cadena caracter
  ]

  # Normalize text and each word to ASCII (strip diacritics) so both accented
  # and unaccented forms are caught by a single comparison.
  unicode_normalize_supported = ''.respond_to?(:unicode_normalize)
  normalize = lambda do |str|
    return str unless unicode_normalize_supported

    str.unicode_normalize(:nfd).gsub(/\p{Mn}/, '')
  end

  normalized_docs = normalize.call(docs_without_code)
  normalized_words = spanish_words.map { |w| normalize.call(w) }.uniq

  has_spanish = normalized_words.any? do |w|
    normalized_docs.match?(/(^|[^\p{L}])#{Regexp.escape(w)}([^\p{L}]|$)/i)
  end

  !has_spanish
end

def run_regression_tests
  puts '[info] running regression tests...'
  test_script = File.join(File.dirname(__FILE__), 'test_ci_policy_checks.rb')
  system('ruby', test_script) || raise('Regression tests failed')
end


def main
  run_regression_tests if github_event_name == 'pull_request'

  if github_event_name != 'pull_request'
    puts '[skip] not a pull_request event'
    return 0
  end

  base = base_ref
  files_details = changed_files(base)
  before = merge_base(base) unless files_details.empty?

  headers_details = files_details.select { |d| HEADER_EXTS.include?(File.extname(d[:path])) }
  headers_changed = headers_details.map { |d| d[:path] }
  sources_changed = files_details.select { |d| %w[.C .cc .cpp .cxx].include?(File.extname(d[:path])) }.map { |d| d[:path] }
  tests_changed = files_details.select { |d| d[:path].start_with?('Tests/') && TEST_EXTS.include?(File.extname(d[:path])) }.map { |d| d[:path] }

  headers_requiring_tests = headers_details.select do |detail|
    p = Pathname.new(detail[:path])
    p.exist? && !vendored_path?(detail[:path]) &&
      header_has_code_changes?(before, detail[:path], detail[:old_path])
  end.map { |d| d[:path] }

  failures = []

  (headers_changed + sources_changed).each do |file|
    p = Pathname.new(file)
    next unless p.exist?
    next if vendored_path?(file)

    failures << "missing/invalid MIT license header: #{file}" if HEADER_EXTS.include?(File.extname(file)) && !mit_license_header?(p)
    failures << "documentation seems to be in Spanish (must be English): #{file}" unless english_documentation?(p)
  end

  if !headers_requiring_tests.empty? && tests_changed.empty?
    failures << "headers with code changes but no Tests/ files changed (add/modify tests): #{headers_requiring_tests.join(', ')}"
  end

  files_details.each do |detail|
    path = detail[:path]
    next unless (std_checked_library_file?(path) || std_checked_test_file?(path)) && File.exist?(path)

    added = added_std_uses(before, path, detail[:old_path])
    next if added.empty?

    names = added.map { |name, n| "std::#{name} (#{n} more)" }.join(', ')
    failures << "#{path} adds standard containers or sorts that Aleph has: #{names}; " \
                'use those of Aleph (Array, DynList, DynSetTree, DynMapTree, DynBinHeap, ' \
                'DynListQueue, in_place_sort(), mergesort()...), or end each line that ' \
                'interoperates with the standard library, or that uses it in a test as an ' \
                "independent oracle, with `// #{STD_INTEROP_MARKER} <why>`"
  end

  failures.concat(long_failures(before, files_details))
  failures.concat(throw_failures(before, files_details))
  failures.concat(cplusplus_failures(files_details))
  failures.concat(moved_from_failures(before, files_details)) unless files_details.empty?

  unless failures.empty?
    failures.each { |f| puts "[fail] #{f}" }
    return 1
  end

  puts "[ok] headers changed: #{headers_changed.size}"
  puts "[ok] headers requiring tests: #{headers_requiring_tests.size}"
  puts "[ok] tests changed: #{tests_changed.size}"
  0
end


if __FILE__ == $0
  exit(main)
end
