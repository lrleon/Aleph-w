#!/usr/bin/env ruby
# frozen_string_literal: true

# Gate of policy-checks: no new cast that may break the rules of strict
# aliasing.
#
# Aleph-w is built under those rules. A conversion between pointers or
# references to types that may not alias, as a reinterpret_cast of a pointer
# to a base class into one to a class derived from it, lets the compiler
# take an access through its result as unrelated to the object. GCC warns
# of every such conversion at -Wstrict-aliasing=1, in its front end. At its
# default level, 3, which is that of -Wall, it misses most of them, and it
# warns of none when the build turns strict aliasing off, so the build of
# the project does not show them.
#
# This script passes every test and every example through the front end of
# GCC at that level and compares the places warned of with those of
# scripts/strict_aliasing_allowed.list, the conversions that were read and
# do not break the rules. A place is a file and the text of its line, so
# that it stays the same when the lines above it move. The gate fails:
#
#   - if a place warned of is not in the list: the access needs a type
#     marked with ALEPH_MAY_ALIAS (ah-aliasing.H) and a case in one of
#     Tests/strict_aliasing_*_test.cc, or another way of reaching the
#     object;
#   - if an entry of the list is not warned of any more: the entry goes, so
#     that the list only shrinks;
#   - if a file does not compile, since then it shows no warning.
#
#   ruby scripts/ci_strict_aliasing_warnings.rb [--jobs N] [--cxx g++]
#        [--root DIR] [--allowed FILE] [--logs DIR] [file...]
#
# With files, only they are compiled, and an entry of the list that is not
# warned of is not an error. Neither is it when a file is left out because
# the package that it needs is missing, as the build leaves out
# Tests/xml_graph_test.cc without libxml++: that file may be the only one
# that reaches the entry. GCC runs in the C locale: with its catalogs
# installed, it writes its diagnostics in the language of the locale.

require 'etc'
require 'fileutils'
require 'open3'
require 'optparse'

module StrictAliasingWarnings
  ALLOWED = 'scripts/strict_aliasing_allowed.list'
  WARNING = /^(.+?):(\d+):\d+: warning: .*\[-Wstrict-aliasing\]\s*$/
  # The environment of the compiler: with its catalogs installed, GCC writes
  # its diagnostics in the language of the locale ("aviso:" in Spanish), and
  # WARNING reads them in English
  COMPILER_ENV = { 'LC_ALL' => 'C' }.freeze
  # The package of pkg-config that a file needs and the build treats as
  # optional: without it the file is left out, with a note
  OPTIONAL = { 'Tests/xml_graph_test.cc' => 'libxml++-2.6' }.freeze

  module_function

  # The tests and the examples of the tree, as paths from its root
  def sources(root)
    (Dir[File.join(root, 'Tests', '*.cc')] + Dir[File.join(root, 'Examples', '*.{cc,C}')])
      .map { |f| f.delete_prefix("#{root}/") }.sort
  end

  # The options of the front end: those of the build of the tests that
  # matter to it, and the level of the warning
  def flags(root)
    %W[-std=c++20 -fsyntax-only -fstrict-aliasing -Wstrict-aliasing=1
       -DMESSAGES -D_GLIBCXX__PTHREADS -D_REENTRANT -DALEPH_EXPECTED_CXX_STANDARD=20
       -I#{root} -I#{root}/Tests -I#{root}/Examples]
  end

  # The options that an optional package adds for the file, or nil if the
  # package is missing
  def optional_flags(file, pkg_config: ENV.fetch('PKG_CONFIG', 'pkg-config'))
    package = OPTIONAL[file] or return []
    out, status = Open3.capture2e(pkg_config, '--cflags', package)
    status.success? ? out.split : nil
  rescue Errno::ENOENT
    nil
  end

  # The places of the files of the tree that the output of a compilation
  # warns of, as pairs of path from the root and line number
  def warned(output, root)
    output.scrub('?').each_line.filter_map do |line|
      m = WARNING.match(line) or next
      [File.expand_path(m[1], root).delete_prefix("#{File.expand_path(root)}/"), m[2].to_i]
    end.uniq
  end

  # The text of a line, as an entry of the list writes it: without the
  # indentation and with one space between words
  def text_of(root, file, line)
    path = File.expand_path(file, root)
    return '' unless File.file?(path)

    File.readlines(path, encoding: 'utf-8', invalid: :replace)[line - 1].to_s.strip.gsub(/\s+/, ' ')
  end

  # The entries of the list: "file | text of the line | why it is allowed".
  # An entry that is there twice allows two lines with that text
  def read_allowed(path)
    entries = Hash.new(0)
    problems = []
    File.readlines(path, encoding: 'utf-8').each_with_index do |raw, i|
      line = raw.strip
      next if line.empty? || line.start_with?('#')

      file, text, why = line.split(' | ', 3).map(&:strip)
      if why.to_s.empty? || text.empty?
        problems << "#{path}:#{i + 1}: an entry is 'file | text of the line | why it is allowed'"
      else
        entries[[file, text.gsub(/\s+/, ' ')]] += 1
      end
    end
    [entries, problems]
  end

  # What the gate objects to: the places warned of that the list does not
  # allow, as [file, line, text], and the entries of the list that are not
  # warned of, as [file, text, how many are left over]
  def compare(places, allowed, root)
    by_entry = Hash.new { |h, k| h[k] = [] }
    places.each { |file, line| by_entry[[file, text_of(root, file, line)]] << line }
    unknown = by_entry.flat_map do |(file, text), lines|
      lines.sort.drop(allowed.fetch([file, text], 0)).map { |line| [file, line, text] }
    end
    stale = allowed.filter_map do |(file, text), count|
      left = count - by_entry.fetch([file, text], []).size
      [file, text, left] if left.positive?
    end
    [unknown.sort, stale.sort]
  end

  # Compiles the files, jobs at a time. Returns the places warned of, the
  # files that did not compile and the ones left out for a missing package
  def sweep(root, files, cxx:, jobs:, logs: nil)
    queue = Queue.new
    files.each { |f| queue << f }
    results = Queue.new
    Array.new([jobs, 1].max) do
      Thread.new do
        loop do
          file = begin
            queue.pop(true)
          rescue ThreadError
            break
          end
          extra = optional_flags(file)
          if extra.nil?
            results << [file, :skipped, '']
            next
          end
          output, status = Open3.capture2e(COMPILER_ENV, cxx, *flags(root), *extra, File.join(root, file))
          File.write(File.join(logs, "#{file.tr('/', '-')}.log"), output.scrub('?')) if logs
          results << [file, status.success? ? :ok : :failed, output]
        end
      end
    end.each(&:join)
    places = []
    failed = []
    skipped = []
    until results.empty?
      file, state, output = results.pop
      case state
      when :skipped then skipped << file
      when :failed then failed << [file, output.scrub('?').lines.grep(/error/).first.to_s.strip]
      end
      places.concat(warned(output, root))
    end
    [places.uniq.sort, failed.sort, skipped.sort]
  end

  # The gate: prints what it found and returns whether it passes
  def main(argv)
    options = { jobs: Etc.nprocessors, cxx: ENV.fetch('CXX', 'g++'), root: File.expand_path('..', __dir__) }
    OptionParser.new do |o|
      o.on('--jobs N', Integer) { |n| options[:jobs] = n }
      o.on('--cxx CXX') { |c| options[:cxx] = c }
      o.on('--root DIR') { |d| options[:root] = File.expand_path(d) }
      o.on('--allowed FILE') { |f| options[:allowed] = f }
      o.on('--logs DIR') { |d| options[:logs] = d }
    end.parse!(argv)
    root = options[:root]
    whole = argv.empty?
    files = whole ? sources(root) : argv.map { |f| File.expand_path(f).delete_prefix("#{root}/") }
    FileUtils.mkdir_p(options[:logs]) if options[:logs]
    allowed, problems = read_allowed(options[:allowed] || File.join(root, ALLOWED))

    places, failed, skipped = sweep(root, files, cxx: options[:cxx], jobs: options[:jobs], logs: options[:logs])
    unknown, stale = compare(places, allowed, root)
    # an entry may be left over only when every file was seen: one that does
    # not compile, or that is left out, may be the only one that reaches it
    stale = [] unless whole && failed.empty? && skipped.empty?

    puts "strict aliasing: #{files.size - skipped.size} files through #{options[:cxx]} -Wstrict-aliasing=1, " \
         "#{places.size} places warned of, #{allowed.values.sum} allowed"
    skipped.each { |f| puts "[skip] #{f}: #{OPTIONAL[f]} is not installed" }
    if whole && skipped.any?
      puts "[note] #{ALLOWED}: with a file left out, an entry that is not warned of is not an error"
    end
    problems.each { |p| puts "[fail] #{p}" }
    failed.each { |f, error| puts "[fail] #{f} does not compile, so it shows no warning: #{error}" }
    unknown.each do |file, line, text|
      puts "[fail] #{file}:#{line}: a cast that may break the rules of strict aliasing: #{text}"
    end
    stale.each do |file, text, left|
      puts "[fail] #{ALLOWED}: no warning any more for #{left} of '#{file} | #{text}': remove the entry"
    end
    unless unknown.empty?
      puts 'Read the object as the type that it has, or through a type marked with ALEPH_MAY_ALIAS ' \
           '(ah-aliasing.H), with a case in Tests/strict_aliasing_*_test.cc. The list of allowed ' \
           'places is only for casts that do not break the rules.'
    end
    ok = problems.empty? && failed.empty? && unknown.empty? && stale.empty?
    puts '[ok] no cast that may break the rules of strict aliasing outside the allowed ones' if ok
    ok
  end
end

exit(StrictAliasingWarnings.main(ARGV) ? 0 : 1) if $PROGRAM_NAME == __FILE__
