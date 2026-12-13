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
#   - each C++ block (```cpp) of the guides, as it is written. One with a
#     line that begins with the definition of main(), out of its comments and
#     literals, is a program. One without it is the body of a function, but
#     for its lines up to the last #include, and on to the #endif of each #if
#     open there and to the end of a line that goes on in the next one, which
#     stay above it: what it uses has to be in the block. Code that is not
#     meant to compile goes in a block of another kind (```text), where a
#     fence of C++ is text. The script does not preprocess: a main() in a
#     group of #if whose condition does not hold, or a member function called
#     main that begins a line, makes a program too;
#   - the examples in the comments of the headers of HEADERS, between @code
#     and @endcode or in a ```cpp block, with their header included. The
#     list is to grow: the examples of the other headers are not checked;
#   - the tables. In a row that names a header, as `Dijkstra.H`, the names
#     of the cell that goes with it have to be in that header, in the
#     namespace Aleph or in the global one;
#   - the files that a guide names, as `Dijkstra.H` or `dijkstra_example.cc`:
#     they have to be in the root, in Examples or in Tests.
#
#   ruby scripts/ci_guide_examples.rb [--jobs N] [--cxx g++] [--root DIR]
#        [--run --library FILE] [--timeout SECONDS]
#
# With --run, the examples are linked with the library too, and run, each in
# an empty directory: they have to end in time and with the status 0. The
# options of CXXFLAGS and LDFLAGS are added to those of the script. The
# compiler runs in the C locale: with its catalogs installed, GCC writes its
# diagnostics in the language of the locale.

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
  # The namespaces that a name of a table may begin with. In any other
  # qualified name, as `File_B_Tree<...>::Read_Only`, the first part is a class
  NAMESPACES = %w[Aleph CA].freeze

  # A piece of code of a file, whose first line is `line`
  Example = Struct.new(:file, :line, :code)
  # What the compiler gets, and the places of the files that it comes from
  Unit = Struct.new(:source, :places)

  module_function

  # The C++ blocks of a guide, or those of the comments of a header, whose
  # code begins in the column of the mark that opens the block. A fence ends
  # with another of the same character, at least as long, as in CommonMark,
  # and a block of another language is skipped whole: a fence in it is text
  def examples(file, text)
    first = /\A([\s*]*)(?:(`{3,}|~{3,})(.*?)|@code(\{\.[^}]*\})?)\s*\z/
    cpp = { fence: /\A(?:cpp|c\+\+|cxx|cc)\z/i, code: /\A(?:\{\.cpp\})?\z/i }
    last = nil  # what ends the block that is open
    start = nil
    found = []
    margin = nil  # that of the block, if it is of C++
    text.each_line.with_index(1) do |line, number|
      if last.nil?
        mark = first.match(line) or next
        fence, kind = mark[2], (mark[2] ? mark[3] : mark[4]).to_s.strip
        next if fence&.start_with?('`') and kind.include?('`')  # not a fence, in CommonMark

        last = /\A[\s*]*#{fence ? "#{fence}#{fence[0]}*" : '@endcode'}\s*\z/
        start = number
        next unless kind.match?(cpp[fence ? :fence : :code])

        margin = mark[1].size
        found << Example.new(file, number + 1, +'')
      elsif line.match?(last)
        last = margin = nil
      elsif margin
        found.last.code << line.sub(/\A[ \t*]{0,#{margin}}/, '')
      end
    end
    raise "#{file}:#{start}: a block of code that does not end" if last

    found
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

  # The program of an example, with the lines of its file
  def program(example)
    header = header_of(example)
    above = header ? "#include <iostream>\n#include <#{header}>\nusing namespace Aleph;\n" : ''
    above += line_directive(example.file, example.line)
    code, inside = blank_text(example.code)
    return above + example.code if code.gsub(SPLICE, '').match?(/^\s*(?:int|auto)\s+main\s*\(/)

    lines = example.code.lines
    body = prologue_size(code.lines)
    body += 1 while inside.include?(body)  # main begins in no comment, literal or spliced line
    "#{above}#{lines.take(body).join}int main()\n{\n" \
      "#{line_directive(example.file, example.line + body)}#{lines.drop(body).join}}\n"
  end

  # The units of the examples: one for those with the same code and the same
  # header, as the blocks that the two guides share
  def example_units(examples)
    examples.group_by { |example| [example.code, header_of(example)] }.values.map do |same|
      Unit.new(program(same.first), same.map { |e| "#{e.file}:#{e.line}" })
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

  # The names that the rows of the tables give to a header: the file, the
  # line, the header and the name. The cell of the names is the second one,
  # or the first one if the header is not there
  def table_names(file, text)
    text.each_line.with_index(1).flat_map do |line, number|
      cells = line.strip.delete_prefix('|').split(/(?<!\\)\|/).map(&:strip)
      at = cells.index { |cell| cell.match?(/\A`[\w.-]+\.H`\z/) } or next []
      names = cells[at.zero? ? 1 : 0].to_s.scan(/`([^`]+)`/).flatten.filter_map { |name| name_of(name) }
      names.map { |name| [file, number, cells[at].delete('`'), name] }
    end
  end

  # The units of the tables: one for each header, which declares its names.
  # The directive is for `::name` to find the names of Aleph too
  def table_units(names)
    names.group_by { |_, _, header, _| header }.map do |header, rows|
      uses = rows.map { |file, line, _, name| "#{line_directive(file, line)}using ::#{name};\n" }
      Unit.new("#include <#{header}>\nusing namespace Aleph;\nnamespace guide\n{\n#{uses.join}}\n",
               rows.map { |file, line, _, _| "#{file}:#{line}" }.uniq)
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

  # What is wrong with an example: its first error, or how its run ended
  def fault(unit, options)
    unless options[:run]
      output, status = compile(unit.source, options, '-fsyntax-only')
      return status.success? ? [] : ["does not compile: #{errors(output).first}"]
    end
    Dir.mktmpdir do |dir|
      program = File.join(dir, 'example')
      libraries = ['-x', 'none', options[:library], *LIBRARIES, *Shellwords.split(ENV.fetch('LDFLAGS', ''))]
      output, status = compile(unit.source, options, '-o', program, libraries: libraries)
      next ["does not compile: #{errors(output).first}"] unless status.success?

      Dir.mkdir(work = File.join(dir, 'work'))
      start = Process.clock_gettime(Process::CLOCK_MONOTONIC)
      output, status = Open3.capture2e('timeout', "--kill-after=#{GRACE}", options[:timeout].to_s, program, chdir: work)
      late = Process.clock_gettime(Process::CLOCK_MONOTONIC) - start >= options[:timeout]
      next [] if status.success?

      ["ends with #{status.signaled? ? "the signal #{status.termsig}" : "the status #{status.exitstatus}"}" \
       "#{late ? ', out of time' : ''}: #{output.scrub('?').lines.last(2).join.strip}"]
    end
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
