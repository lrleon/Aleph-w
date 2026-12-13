#!/usr/bin/env ruby
# frozen_string_literal: true

# Gate of policy-checks: the examples of the guides compile, and the names
# of their tables exist.
#
# README.md and README.es.md are the first code of Aleph-w that a user
# copies, and nothing compiled it: in 7.11.0, 41 of the 106 programs of the
# two guides did not compile, 6 others aborted, and the tables gave to 18
# headers names that they do not have. This script checks:
#
#   - each C++ block of the guides, as GitHub shows it: the first word after
#     its fence is its language (```cpp), and a block in a quote (>) or in
#     an item of a list counts too. It passes if it compiles as the body of
#     a function, but for its lines up to the last #include, and on to the
#     #endif of each #if open there and to the end of a line that goes on in
#     the next one, which stay above it, or, if it names main out of its
#     comments and literals, as a program, as it is: what it uses has to be
#     in the block. One with a line that begins with the definition of
#     main() is tried first as a program, and its errors are those that the
#     gate gives if it compiles in neither way. Code that is not meant to
#     compile goes in a block of another kind (```text), where a fence of
#     C++ is text;
#   - the examples in the comments of the headers of HEADERS, as Doxygen
#     reads them, with their header included: between @code or \code, of
#     C++ or of no language, and its end, or in a ```cpp block. The list is
#     to grow: the examples of the other headers are not checked;
#   - the tables. In a row that names a header, as `Dijkstra.H`, or more than
#     one, with a link or not, the names of the cell that goes with it have
#     to be in one of those headers, in the namespace Aleph or in the global
#     one. Of a name, only its class or its function is checked: arguments,
#     as in `Thing<T>`, and members, as in `Thing::get()`, are text. A row in
#     a block of code is text too;
#   - the files that a guide names, as `Dijkstra.H` or `dijkstra_example.cc`:
#     they have to be in the root, in Examples or in Tests.
#
#   ruby scripts/ci_guide_examples.rb [--jobs N] [--cxx g++] [--root DIR]
#        [--run --library FILE] [--timeout SECONDS]
#
# With --run, the examples are linked with the library too, and run, each in
# an empty directory and in a group of processes of its own: they have to
# end in time and with the status 0. What one leaves running when it ends is
# killed, as is the group of one out of time, or of one that runs when the
# gate is stopped, as with ^C. The options of CXXFLAGS and LDFLAGS are added
# to those of the script. The compiler runs in the C locale: with its
# catalogs installed, GCC writes its diagnostics in the language of the
# locale.

require 'etc'
require 'open3'
require 'optparse'
require 'shellwords'
require 'tmpdir'

module GuideExamples
  GUIDES = %w[README.md README.es.md].freeze
  HEADERS = %w[net_apps.H tpl_netcapgraph.H].freeze
  COMPILER_ENV = { 'LC_ALL' => 'C' }.freeze
  # What an example is linked with, besides the library
  LIBRARIES = %w[-lgmpxx -lgmp -lmpfr -pthread].freeze
  # The seconds that an example out of time has to end, before it is killed
  GRACE = 2
  # The bytes of what an example writes that the gate keeps: the last ones
  KEPT = 65_536
  # The namespaces that a name of a table may begin with. In any other
  # qualified name, as `File_B_Tree<...>::Read_Only`, the first part is a class
  NAMESPACES = %w[Aleph CA].freeze

  # A piece of code of a file, whose first line is `line`
  Example = Struct.new(:file, :line, :code)
  # What the compiler gets, and the places of the files that it comes from;
  # `other` is the example in the other way, tried if `source` does not compile
  Unit = Struct.new(:source, :places, :other)

  module_function

  # A mark of a quote of Markdown, which holds what follows it in the line
  QUOTE = /\A {0,3}>[ \t]?/
  # A line that opens a block: after the marks of the items of lists that
  # hold it, if it is their first line, a fence, as ```cpp, or a command of
  # Doxygen, as @code{.cpp}
  OPEN = /\A((?:[ \t]*(?:[*+-]|\d{1,9}[.)])[ \t]+)*[ \t]*)(?:(`{3,}|~{3,})(.*)|[@\\]code(\{[^}]*\})?)\s*\z/
  # The names of C++ after a fence, and in a command of Doxygen
  CPP = /\A(?:cpp|c\+\+|cxx|cc)\z/i

  # The C++ blocks of a guide, or those of the comments of a header, whose
  # code begins in the column of the mark that opens the block: up to that
  # column, its lines lose their spaces, and only them. A fence ends with
  # another of the same character, at least as long, as in CommonMark, and
  # a block of another language is skipped whole: a fence in it is text. A
  # block in a quote ends with it, in the first line without its marks. The
  # numbers of the lines in blocks, of any language, go to `inside`
  def examples(file, text, inside = [])
    lines = file.end_with?('.md') ? text.each_line.with_index(1).map { |line, n| [n, line.chomp] } : comment_lines(text)
    found = []
    open = nil  # the block that is open: its quotes, what ends it, its line and its margin, if it is of C++
    lines.each do |number, line|
      if open and (rest = unquote(line, open[:quotes]))
        inside << number
        if rest.match?(open[:last])
          open = nil
        elsif open[:margin]
          found.last.code << rest.sub(/\A[ \t]{0,#{open[:margin]}}/, '') << "\n"
        end
        next
      end
      open = nil  # if one was, its quote ends, and the block with it
      quotes = 0
      while (mark = QUOTE.match(line))
        line = mark.post_match
        quotes += 1
      end
      mark = OPEN.match(line) or next
      fence = mark[2]
      next if fence&.start_with?('`') and mark[3].include?('`')  # not a fence, in CommonMark

      kind = fence ? mark[3].split.first.to_s : mark[4].to_s.delete_prefix('{.').delete_suffix('}')
      open = { quotes: quotes, line: number, last: /\A[ \t]*#{fence ? "#{fence}#{fence[0]}*" : '[@\\\\]endcode'}\s*\z/ }
      next unless kind.match?(CPP) or (fence.nil? and kind.empty?)

      open[:margin] = mark[1].size
      found << Example.new(file, number + 1, +'')
    end
    raise "#{file}:#{open[:line]}: a block of code that does not end" if open

    found
  end

  # The line without `quotes` marks of quotes, or nil if it has fewer: its
  # quote, and what is in it, ends
  def unquote(line, quotes)
    quotes.times { line = QUOTE.match(line)&.post_match or return nil }
    line
  end

  # The lines of the comments of a header as Doxygen reads them, each with
  # its number: without the mark that opens a comment, // or /*, nor that
  # which ends it, nor the *s that begin the other lines of a /* comment,
  # unless a name or a ( follows them, as in *p = 1, which is code. What is
  # out of a comment is not there, as a literal of C++
  def comment_lines(text)
    text.to_enum(:scan, TEXT).map { Regexp.last_match }.select { |m| m[0].start_with?('/') }.flat_map do |m|
      first = m.pre_match.count("\n") + 1
      m[0].lines.each_with_index.map do |line, i|
        line = line.chomp.delete_suffix('*/')
        [first + i, i.zero? ? line.sub(%r{\A/(?:/[/!]?|\*[*!]?)}, '') : line.sub(/\A[ \t]*\*++(?![\w(])/, '')]
      end
    end
  end

  # The header that an example of its comments needs; nil for one of a guide
  def header_of(example)
    example.file if example.file.end_with?('.H')
  end

  # The directive that gives to the compiler a line of a file
  def line_directive(file, line)
    %(#line #{line} "#{file}"\n)
  end

  # The comments and the literals of C++, in which a main() or a directive is
  # text: a raw string up to its delimiter, and a comment or a string on
  # through a line that ends in a backslash
  TEXT = %r{//(?:[^\\\n]|\\.)*|/\*.*?\*/|\b(?:u8|[uUL])?R"([^()\\\s"]{0,16})\(.*?\)\1"|"(?:\\.|[^"\\\n])*"|
            '(?:\\.|[^'\\\n])*'}mx

  # A backslash at the end of a line, which joins it to the next one, as GCC
  # and Clang do also with spaces after it
  SPLICE = /\\[ \t\r]*\n/

  # The code with its comments and literals made blank, each of their
  # characters but the ends of lines a space: a comment still parts two
  # words, and each line stays where it was. And the lines that begin in one
  # of them, or that go on with the line above
  def blank_text(code)
    inside = []
    blank = code.gsub(TEXT) do |text|
      line = Regexp.last_match.pre_match.count("\n")
      text.count("\n").times { |n| inside << line + n + 1 }
      text.gsub(/[^\n]/, ' ')
    end
    blank.lines.each_with_index { |line, i| inside << i + 1 if line.match?(/#{SPLICE}\z/) }
    [blank, inside]
  end

  # How many lines of a fragment stay above main, of its lines with their
  # comments and literals made blank: those up to its last #include, and on
  # to the #endif of each #if that is open there, whether its condition holds
  # or not
  def prologue_size(lines)
    last = lines.rindex { |line| line.match?(/\A\s*#\s*include\b/) } or return 0
    depth = 0
    lines.each_with_index do |line, i|
      depth += 1 if line.match?(/\A\s*#\s*if(?:n?def)?\b/)
      depth -= 1 if line.match?(/\A\s*#\s*endif\b/)
      return i + 1 if i >= last and depth <= 0
    end
    last + 1  # an #if that does not end: the compiler says it
  end

  # The ways of an example, with the lines of its file: as a program, as it
  # is, and as the body of main(). First goes the way that it seems to be: a
  # program if a line begins with the definition of main(). One that does
  # not name main, out of its comments and literals, is only a body
  def ways(example)
    header = header_of(example)
    above = header ? "#include <iostream>\n#include <#{header}>\nusing namespace Aleph;\n" : ''
    above += line_directive(example.file, example.line)
    code, inside = blank_text(example.code)
    lines = example.code.lines
    body = prologue_size(code.lines)
    body += 1 while inside.include?(body)  # main begins in no comment, literal or spliced line
    ways = [above + example.code, "#{above}#{lines.take(body).join}int main()\n{\n" \
                                  "#{line_directive(example.file, example.line + body)}#{lines.drop(body).join}}\n"]
    return ways if code.gsub(SPLICE, '').match?(/^\s*(?:int|auto)\s+main\s*\(/)

    code.match?(/\bmain\b/) ? ways.reverse : ways.drop(1)
  end

  # The way of an example that is tried first
  def program(example)
    ways(example).first
  end

  # The units of the examples: one for those with the same code and the same
  # header, as the blocks that the two guides share
  def example_units(examples)
    examples.group_by { |example| [example.code, header_of(example)] }.values.map do |same|
      first, other = ways(same.first)
      Unit.new(first, same.map { |e| "#{e.file}:#{e.line}" }, other)
    end
  end

  # The part of a name of a table that a using-declaration takes, without
  # arguments nor members: Gen_Polynomial of `Gen_Polynomial<C>`, and
  # CA::Dense_Cell_Storage of `CA::Dense_Cell_Storage::view()`. It is nil if
  # the text is not a name, as `...`
  def name_of(text)
    parts = text.gsub(/<.*>|\(.*\)/, '').split('::')
    spaces = parts.take_while { |part| NAMESPACES.include?(part) }
    name = parts[spaces.size]
    (spaces - ['Aleph'] + [name]).join('::') if name&.match?(/\A[A-Za-z_]\w*\z/)
  end

  # The headers of a cell of a table that has only headers, as `Dijkstra.H`,
  # each with a link or not, and apart by commas, slashes or words, as
  # [`a.H`](a.H) or `b.H`; nil for any other cell
  def headers_of(cell)
    header = /`[\w.-]+\.H`/
    plain = cell.gsub(/\[(#{header})\]\([^)]*\)/, '\1')
    plain.match?(/\A#{header}(?:(?:\s*[,\/&]\s*|\s+(?:and|or|y|o)\s+|\s+)#{header})*\z/) or return nil
    plain.scan(header).map { |name| name.delete('`') }
  end

  # The names that the rows of the tables give to their headers: the file,
  # the line, the headers and the name. The cell of the names is the second
  # one, or the first one if the headers are not there. A row in a block of
  # code is text
  def table_names(file, text)
    inside = []
    examples(file, text, inside)
    inside = inside.to_h { |number| [number, true] }
    text.each_line.with_index(1).flat_map do |line, number|
      next [] if inside[number]

      cells = line.strip.delete_prefix('|').split(/(?<!\\)\|/).map(&:strip)
      at = cells.index { |cell| headers_of(cell) } or next []
      names = cells[at.zero? ? 1 : 0].to_s.scan(/`([^`]+)`/).flatten.filter_map { |name| name_of(name) }
      names.map { |name| [file, number, headers_of(cells[at]), name] }
    end
  end

  # The units of the tables: one for each set of headers, which declare its
  # names. The directive is for `::name` to find the names of Aleph too
  def table_units(names)
    names.group_by { |_, _, headers, _| headers }.map do |headers, rows|
      uses = rows.map { |file, line, _, name| "#{line_directive(file, line)}using ::#{name};\n" }
      Unit.new("#{headers.map { |header| "#include <#{header}>\n" }.join}using namespace Aleph;\nnamespace guide\n" \
               "{\n#{uses.join}}\n", rows.map { |file, line, _, _| "#{file}:#{line}" }.uniq)
    end
  end

  # The headers and the examples that a guide names and that are not in the tree
  def missing_files(root, file, text)
    text.each_line.with_index(1).flat_map do |line, number|
      line.scan(/`([\w-]+\.(?:H|cc|C))`/).flatten.filter_map do |name|
        next if %w[. Examples Tests].any? { |dir| File.file?(File.join(root, dir, name)) }

        "#{file}:#{number}: there is no file #{name}"
      end
    end
  end

  # What the compiler says of a source, and whether it took it
  def compile(source, options, *action, libraries: [])
    flags = Shellwords.split(ENV.fetch('CXXFLAGS', ''))
    Open3.capture2e(COMPILER_ENV, options[:cxx], '-std=c++20', "-I#{options[:root]}", *flags, *action,
                    '-x', 'c++', '-', *libraries, stdin_data: source)
  end

  # The lines of a failed compilation that say an error, or its last one: a
  # compiler that dies may say none
  def errors(output)
    lines = output.scrub('?').lines.map(&:strip)
    found = lines.grep(/error:|undefined reference/).uniq
    found.empty? ? [lines.last.to_s] : found
  end

  # What is wrong with an example: nothing if one of its ways compiles, and
  # runs well with --run. Else how the run of the way that compiles ended,
  # or the first error of the way that it seems to be. No example compiles
  # in both ways: as a body, it has no main(), and as a program, it has one
  def fault(unit, options)
    found = check(unit.source, options)
    return found if found.empty? or unit.other.nil?

    other = check(unit.other, options)
    other.empty? || !other.first.start_with?('does not compile') ? other : found
  end

  # What is wrong with a source: its first error, or how its run ended
  def check(source, options)
    unless options[:run]
      output, status = compile(source, options, '-fsyntax-only')
      return status.success? ? [] : ["does not compile: #{errors(output).first}"]
    end
    Dir.mktmpdir do |dir|
      program = File.join(dir, 'example')
      libraries = ['-x', 'none', options[:library], *LIBRARIES, *Shellwords.split(ENV.fetch('LDFLAGS', ''))]
      output, status = compile(source, options, '-o', program, libraries: libraries)
      next ["does not compile: #{errors(output).first}"] unless status.success?

      Dir.mkdir(work = File.join(dir, 'work'))
      output, status, late = run(program, work, options[:timeout])
      next [] if status.success? and not late

      how = status.signaled? ? "the signal #{status.termsig}" : "the status #{status.exitstatus}"
      ["#{late ? "does not end in #{options[:timeout]} s" : "ends with #{how}"}: #{output.lines.last(2).join.strip}"]
    end
  end

  # Runs a program in `dir`, in a group of processes of its own, with what it
  # writes in a pipe: its status, the last KEPT bytes that it wrote, and
  # whether it did not end in `seconds`. Then its group is asked to end, and
  # killed GRACE seconds later. When the program ends, what it leaves in its
  # group is killed, and the pipe is read no longer than GRACE seconds more:
  # no process can keep the gate waiting. If the gate stops first, as with
  # ^C, the group of the program is killed too
  def run(program, dir, seconds)
    reader, writer = IO.pipe
    pid = Process.spawn(program, chdir: dir, in: File::NULL, %i[out err] => writer, pgroup: true)
    writer.close
    written = Thread.new do
      text = String.new  # of bytes
      loop do
        text << reader.readpartial(KEPT)
        text = text.byteslice(-KEPT, KEPT) if text.bytesize > KEPT
      end
    rescue IOError  # the end of the pipe, or its close
      text
    end
    waiter = Process.detach(pid)
    late = waiter.join(seconds).nil?
    if late
      signal_group('TERM', pid)
      signal_group('KILL', pid) unless waiter.join(GRACE)
    end
    status = waiter.value
    signal_group('KILL', pid)
    reader.close unless written.join(GRACE)
    [written.value.force_encoding('UTF-8').scrub('?'), status, late]
  ensure
    signal_group('KILL', pid) if pid and status.nil?  # the gate stops before the program
    [reader, writer].each { |end_| end_.close unless end_.nil? or end_.closed? }
  end

  # Sends a signal to the group of processes of `pid`, if it is still there
  def signal_group(signal, pid)
    Process.kill(signal, -pid)
  rescue Errno::ESRCH, Errno::EPERM
    nil
  end

  # The names of a table that its header does not have
  def unknown_names(unit, options)
    output, status = compile(unit.source, options, '-fsyntax-only')
    status.success? ? [] : errors(output)
  end

  # Maps the items with the block, in `jobs` threads
  def in_parallel(items, jobs)
    queue = Queue.new
    items.each { |item| queue << item }
    queue.close
    threads = Array.new([jobs, 1].max) do
      Thread.new do
        done = []
        while (item = queue.pop)
          done << [item, yield(item)]
        end
        done
      end
    end
    threads.flat_map(&:value)
  end

  def parse(argv)
    options = { jobs: Etc.nprocessors, cxx: ENV.fetch('CXX', 'g++'), root: File.expand_path('..', __dir__),
                timeout: 60 }
    OptionParser.new do |o|
      o.on('--jobs N', Integer) { |n| options[:jobs] = n }
      o.on('--cxx CXX') { |c| options[:cxx] = c }
      o.on('--root DIR') { |d| options[:root] = File.expand_path(d) }
      o.on('--run') { options[:run] = true }
      o.on('--library FILE') { |f| options[:library] = File.expand_path(f) }
      o.on('--timeout SECONDS', Integer) { |s| options[:timeout] = s }
    end.parse!(argv)
    abort '--run needs the library: --library FILE' if options[:run] && options[:library].nil?
    options
  end

  # The gate: prints what it found and returns whether it passes
  def main(argv)
    options = parse(argv)
    texts = (GUIDES + HEADERS).to_h { |f| [f, File.read(File.join(options[:root], f), encoding: 'utf-8')] }
    guides = texts.slice(*GUIDES)
    blocks = texts.flat_map { |file, text| examples(file, text) }
    units = example_units(blocks)
    names = guides.flat_map { |file, text| table_names(file, text) }
    tables = table_units(names)

    faults = guides.flat_map { |file, text| missing_files(options[:root], file, text) }
    in_parallel(units, options[:jobs]) { |unit| fault(unit, options) }.each do |unit, found|
      found.each { |text| faults << "#{unit.places.join(', ')}: the example #{text}" }
    end
    in_parallel(tables, options[:jobs]) { |unit| unknown_names(unit, options) }.each do |unit, found|
      found.each { |text| faults << "a table names what its header does not have (#{unit.places.join(', ')}): #{text}" }
    end

    done = options[:run] ? 'compiled and run' : 'compiled'
    puts "guides: #{blocks.size} examples, #{units.size} different, #{done} with #{options[:cxx]}; " \
         "#{names.size} names of #{tables.size} headers"
    faults.sort.each { |text| puts "[fail] #{text}" }
    puts '[ok] the examples of the guides compile, and the names of their tables exist' if faults.empty?
    faults.empty?
  end
end

exit(GuideExamples.main(ARGV) ? 0 : 1) if $PROGRAM_NAME == __FILE__
