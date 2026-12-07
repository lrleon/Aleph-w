#!/usr/bin/env ruby
# frozen_string_literal: true

# Reads the XML report of cppcheck (--xml --xml-version=2) and writes it as
# Markdown: each finding once, with a source file whose analysis reported
# it, and apart the places that cppcheck could not parse. Those are limits of
# the analyzer, not of the code, which the CI compiles with GCC, Clang and
# MSVC: they do not fail. But cppcheck gives up the whole analysis of every
# source file that includes one, so with --compile-commands the report also
# says how many compile commands of the build cppcheck analyzed, from the
# files that the compiler lists for each (-MM). It fails when there is a
# finding, unless --no-fail. The notes of cppcheck (severity "information")
# are not listed.
#
# Usage:
#   ruby scripts/cppcheck_report.rb [--root DIR] [--out FILE] [--append]
#                                   [--no-fail] [--compile-commands FILE]
#                                   [--ignore DIR]... cppcheck.xml
#
# --root removes that prefix from the paths (the checkout, absolute or
# relative to the current directory); --out writes the Markdown there
# instead of the standard output, and --append adds it to the end of that
# file, as $GITHUB_STEP_SUMMARY wants. --compile-commands takes the
# compile_commands.json that cppcheck analyzed, and --ignore leaves out of
# the count the sources under DIR (relative to the root, or absolute), as the
# option -i of cppcheck. With --compile-commands and without --root, the
# paths are made relative to the current directory.

require 'etc'
require 'json'
require 'open3'
require 'optparse'
require 'rexml/document'
require 'set'
require 'shellwords'

# The messages of cppcheck about its own parsing, not about the code
ANALYZER_LIMITS = %w[
  syntaxError internalAstError unknownMacro internalError cppcheckError
  preprocessorErrorDirective templateRecursion instantiationError
].to_set.freeze

# The order of the severities in the report, the gravest first
SEVERITIES = %w[error warning portability performance style].freeze

# One message of cppcheck at one place, with the files that reported it
Finding = Struct.new(:id, :severity, :message, :file, :line, :sources, keyword_init: true)

# A path relative to root, when it is under root
def relative(path, root)
  return path if root.nil? || root.empty?

  prefix = root.end_with?('/') ? root : "#{root}/"
  path.start_with?(prefix) ? path.delete_prefix(prefix) : path
end

# The messages of the report, each once per place. Returns the cppcheck
# version and the list of Finding, notes left out.
def read_report(xml, root: nil)
  doc = REXML::Document.new(xml)
  version = doc.elements['results/cppcheck']&.attributes&.[]('version') || '?'
  found = {}
  doc.elements.each('results/errors/error') do |e|
    severity = e.attributes['severity']
    next if severity == 'information'

    location = e.elements['location'] # the first one: where it happens
    source = e.attributes['file0'] || location&.attributes&.[]('file') || ''
    file = relative(location ? location.attributes['file'] : source, root)
    line = location ? location.attributes['line'].to_i : 0
    key = [e.attributes['id'], file, line, e.attributes['msg']]
    finding = found[key] ||= Finding.new(id: key[0], severity: severity, message: key[3],
                                         file: file, line: line, sources: Set.new)
    finding.sources << relative(source, root)
  end
  [version, found.values]
end

def limit?(finding)
  ANALYZER_LIMITS.include?(finding.id)
end

# The options of a compile command that write its dependencies as it
# compiles: with them, -MM would write its rule to a file and not to the
# standard output. These take no argument
DEPENDENCY_FLAGS = %w[-MD -MMD -MP].freeze

# Those that take one, apart (-MF deps.d) or joined (-MFdeps.d), and -o,
# whose file would take the rule of -MM too. The other options of Clang
# that begin with -o (-objcmt-..., -object-file-name=) do not change what a
# source includes, and GCC has none
DEPENDENCY_OPTIONS = %w[-o -MF -MT -MQ].freeze

# The compile command of an entry of compile_commands.json, changed to list
# the files that its source includes (-MM) instead of compiling it, on the
# standard output
def dependency_command(entry)
  args = (entry['arguments'] || entry['command'].shellsplit).dup
  command = []
  until args.empty?
    arg = args.shift
    if DEPENDENCY_OPTIONS.include?(arg)
      args.shift
    elsif !DEPENDENCY_FLAGS.include?(arg) && !arg.start_with?(*DEPENDENCY_OPTIONS)
      command << (arg == '-c' ? '-MM' : arg)
    end
  end
  command
end

# The files of a rule of make as -MM writes it, the source and then what it
# includes, relative to root. In a path, -MM writes a space, a tab or a #
# after a backslash, and a $ as $$
def rule_files(rule, directory, root)
  rule.gsub("\\\n", ' ').split(':', 2).last.to_s.scan(/(?:\\[ \t#]|[^\s])+/).map do |path|
    path = path.gsub(/\\([ \t#])/, '\1').gsub('$$', '$')
    relative(File.expand_path(path, directory), root)
  end
end

# The files that the source of a compile command includes, or nil when the
# compiler could not list them
def list_includes(entry, root)
  out, status = Open3.capture2e(*dependency_command(entry), chdir: entry['directory'])
  status.success? ? rule_files(out, entry['directory'], root) : nil
rescue SystemCallError
  nil
end

# list_includes() of each compile command whose source is not under a
# directory of ignore, relative to root or absolute, in as many threads as
# processors
def includes(entries, root, ignore: [])
  dirs = ignore.map { |dir| File.join(File.expand_path(dir, root), '') }
  entries = entries.reject do |e|
    source = File.expand_path(e['file'], e['directory'])
    dirs.any? { |dir| source.start_with?(dir) }
  end
  queue = Queue.new
  entries.each_index { |i| queue << i }
  queue.close
  found = Array.new(entries.size)
  Array.new(Etc.nprocessors) do
    Thread.new do
      while (i = queue.pop)
        found[i] = list_includes(entries[i], root)
      end
    end
  end.each(&:join)
  found
end

# How many compile commands cppcheck analyzed, gave up (their sources include
# a place that it could not parse) and could not be listed, from includes()
def coverage(listed, limits)
  places = limits.to_set(&:file)
  unknown = listed.count(&:nil?)
  given_up = listed.count { |files| files&.any? { |f| places.include?(f) } }
  { analyzed: listed.size - unknown - given_up, given_up: given_up, unknown: unknown }
end

# What coverage() says, in a sentence
def coverage_text(cov)
  total = cov.values.sum
  text = if cov[:given_up].zero? && cov[:unknown].zero?
           "cppcheck analyzed all the #{total} compile commands."
         else
           "cppcheck analyzed #{cov[:analyzed]} of #{total} compile commands."
         end
  if cov[:given_up].positive?
    text += " It gave up #{cov[:given_up]}: their sources include a place that it could not parse."
  end
  text += " The compiler could not list the includes of #{cov[:unknown]}." if cov[:unknown].positive?
  text
end

def order(findings)
  findings.sort_by do |f|
    [SEVERITIES.index(f.severity) || SEVERITIES.size, f.file, f.line, f.id]
  end
end

# The first source file, in order, whose analysis reported a finding, and
# how many others did. cppcheck reports a finding of a header once, from
# the file whose analysis found it first, so there is mostly one.
def reported_from(finding)
  first, *rest = finding.sources.sort
  rest.empty? ? "`#{first}`" : "`#{first}` and #{rest.size} more"
end

# A cell of a Markdown table: one line, without pipes that cut it
def cell(text)
  text.to_s.gsub(/\s+/, ' ').gsub('|', '\\|')
end

def table(findings, with_severity:)
  head = ['Id', 'Where', 'Message', 'Reported from']
  head = ['Severity'] + head if with_severity
  rows = order(findings).map do |f|
    row = [f.id, "`#{f.file}:#{f.line}`", cell(f.message), reported_from(f)]
    with_severity ? [f.severity] + row : row
  end
  (["| #{head.join(' | ')} |", "|#{'---|' * head.size}"] +
   rows.map { |r| "| #{r.join(' | ')} |" }).join("\n")
end

# The report; cov, from coverage(), when the compile commands were given
def markdown(version, findings, cov = nil)
  real = findings.reject { |f| limit?(f) }
  limits = findings.select { |f| limit?(f) }
  text = ["## cppcheck #{version}", '',
          "#{real.size} finding(s); #{limits.size} place(s) that cppcheck could not parse.", '']
  text += [coverage_text(cov), ''] if cov
  text += ['### Findings', '', table(real, with_severity: true), ''] unless real.empty?
  unless limits.empty?
    text += ['### Places that cppcheck could not parse', '',
             'Limits of the analyzer, not of the code: cppcheck gives up the whole ' \
             'analysis of every source file that includes one of them.', '',
             table(limits, with_severity: false), '']
  end
  text.join("\n")
end

def main(argv)
  options = { root: nil, out: nil, append: false, fail: true, compile_commands: nil, ignore: [] }
  parser = OptionParser.new do |o|
    o.banner = 'usage: cppcheck_report.rb [--root DIR] [--out FILE] [--append] [--no-fail] ' \
               '[--compile-commands FILE] [--ignore DIR]... cppcheck.xml'
    o.on('--root DIR', 'prefix to remove from the paths') { |v| options[:root] = v }
    o.on('--out FILE', 'write the Markdown to FILE') { |v| options[:out] = v }
    o.on('--append', 'add the Markdown to the end of FILE') { options[:append] = true }
    o.on('--no-fail', 'exit 0 even with findings') { options[:fail] = false }
    o.on('--compile-commands FILE', 'count what cppcheck analyzed of them') do |v|
      options[:compile_commands] = v
    end
    o.on('--ignore DIR', 'leave out of the count the sources under DIR') { |v| options[:ignore] << v }
  end
  parser.parse!(argv)
  abort parser.banner unless argv.size == 1

  # Absolute, as the files of the rules of make, also when it is . or ..
  options[:root] = File.expand_path(options[:root]) if options[:root]
  options[:root] ||= Dir.pwd if options[:compile_commands]
  version, findings = read_report(File.read(argv[0]), root: options[:root])
  cov = nil
  if options[:compile_commands]
    entries = JSON.parse(File.read(options[:compile_commands]))
    listed = includes(entries, options[:root], ignore: options[:ignore])
    cov = coverage(listed, findings.select { |f| limit?(f) })
  end
  text = markdown(version, findings, cov)
  if options[:out]
    File.open(options[:out], options[:append] ? 'a' : 'w') { |io| io.puts(text) }
  else
    puts text
  end
  real = findings.reject { |f| limit?(f) }
  real.each { |f| warn "#{f.file}:#{f.line}: #{f.severity}: #{f.id}: #{f.message}" }
  options[:fail] && !real.empty? ? 1 : 0
end

exit(main(ARGV)) if $PROGRAM_NAME == __FILE__
