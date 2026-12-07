#!/usr/bin/env ruby
# frozen_string_literal: true

require 'json'
require 'minitest/autorun'
require 'tmpdir'
require_relative 'cppcheck_report'

# Tests of the summary of the report of cppcheck that Full Analysis writes
class TestCppcheckReport < Minitest::Test
  ROOT = '/work/Aleph-w'

  # A report of cppcheck: one message of a header from two files (the
  # second in order first), a place that it could not parse, a note and a
  # finding of a source with a pipe
  REPORT = <<~XML
    <?xml version="1.0" encoding="UTF-8"?>
    <results version="2">
        <cppcheck version="2.13.0"/>
        <errors>
            <error id="uninitMemberVar" severity="warning" msg="Member variable &apos;A::p&apos; is not initialized." verbose="v" file0="#{ROOT}/Tests/b.cc">
                <location file="#{ROOT}/ahFunction.H" line="535" column="3"/>
            </error>
            <error id="uninitMemberVar" severity="warning" msg="Member variable &apos;A::p&apos; is not initialized." verbose="v" file0="#{ROOT}/Tests/a.cc">
                <location file="#{ROOT}/ahFunction.H" line="535" column="3"/>
            </error>
            <error id="syntaxError" severity="error" msg="syntax error" verbose="syntax error" file0="#{ROOT}/Examples/c.cc">
                <location file="#{ROOT}/ah-concepts.H" line="178" column="51"/>
            </error>
            <error id="toomanyconfigs" severity="information" msg="Too many #ifdef configurations" verbose="v"/>
            <error id="passedByValue" severity="performance" msg="Parameter &apos;a|b&apos; is passed by value." verbose="v" file0="#{ROOT}/Examples/d.cc">
                <location file="#{ROOT}/Examples/d.cc" line="12" column="7"/>
            </error>
        </errors>
    </results>
  XML

  # Only what cppcheck could not parse
  LIMITS_ONLY = REPORT.gsub(%r{<error id="(?:uninitMemberVar|passedByValue)".*?</error>}m, '')

  # A compiler that only lists includes, as -MM: the source of a.cc, and of
  # the one under third_party, includes ah-concepts.H after a continuation
  # line; that of e.cc includes "a b.H", whose space it escapes as GCC does;
  # that of c.cc fails. As GCC, it writes the rule to the file of -MF, or
  # else to that of -o, apart or joined, when there is one, and not to the
  # standard output
  FAKE_COMPILER = <<~'RUBY'
    abort 'not -MM' unless ARGV.include?('-MM') && !ARGV.include?('-c')
    source = ARGV.last
    exit 1 if source.end_with?('c.cc')
    more = source.end_with?('a.cc') || source.include?('third_party') ? " \\\n ../ah-concepts.H" : ''
    more = ' ../a\\ b.H' if source.end_with?('e.cc')
    rule = "x.o: #{source}#{more}\n"
    file = ARGV.index('-MF')
    output = ARGV.index { |a| a.start_with?('-o') }
    file = file ? ARGV[file + 1] : output && (ARGV[output] == '-o' ? ARGV[output + 1] : ARGV[output][2..])
    file ? File.write(file, rule) : print(rule)
  RUBY

  def findings(xml = REPORT)
    read_report(xml, root: ROOT).last
  end

  def run_main(xml, *options)
    Dir.mktmpdir do |dir|
      path = File.join(dir, 'cppcheck.xml')
      File.write(path, xml)
      out = File.join(dir, 'report.md')
      status = nil
      _, err = capture_io { status = main([*options, '--root', ROOT, '--out', out, path]) }
      [status, File.read(out), err]
    end
  end

  def test_a_message_of_a_header_is_one_finding_with_the_files_that_reported_it
    warning = findings.find { |f| f.id == 'uninitMemberVar' }
    assert_equal 'ahFunction.H', warning.file
    assert_equal 535, warning.line
    assert_equal ["Member variable 'A::p' is not initialized."], [warning.message]
    assert_equal Set['Tests/a.cc', 'Tests/b.cc'], warning.sources
  end

  # cppcheck writes first where the finding is, and after it the places that
  # lead there, as the call of std::move before an access of the moved
  def test_the_place_of_a_finding_is_its_first_location
    xml = <<~XML
      <?xml version="1.0" encoding="UTF-8"?>
      <results version="2">
          <cppcheck version="2.13.0"/>
          <errors>
              <error id="accessMoved" severity="warning" msg="Access of moved variable &apos;a&apos;." verbose="v" file0="#{ROOT}/Tests/e.cc">
                  <location file="#{ROOT}/Tests/e.cc" line="497" column="44" info="Access of moved variable &apos;a&apos;."/>
                  <location file="#{ROOT}/Tests/e.cc" line="494" column="19" info="Calling std::move(a)"/>
              </error>
          </errors>
      </results>
    XML
    finding = findings(xml).first
    assert_equal ['Tests/e.cc', 497], [finding.file, finding.line]
  end

  def test_a_compile_command_lists_the_includes_instead_of_compiling
    entry = { 'directory' => '/b', 'command' => 'c++ -DX -I/r -o a.o -c /r/a.cc' }
    assert_equal %w[c++ -DX -I/r -MM /r/a.cc], dependency_command(entry)
    entry = { 'directory' => '/b', 'arguments' => ['c++', '-o', 'a.o', '-c', '/r/a b.cc'] }
    assert_equal ['c++', '-MM', '/r/a b.cc'], dependency_command(entry)
    entry = { 'directory' => '/b', 'command' => 'c++ -DX -oa.o -c /r/a.cc' }
    assert_equal %w[c++ -DX -MM /r/a.cc], dependency_command(entry)
  end

  # As the compile commands of a build that writes the dependencies as it
  # compiles: with them, -MM would write its rule to the file of -MF
  def test_a_compile_command_leaves_out_the_options_that_write_the_dependencies
    entry = { 'directory' => '/b',
              'command' => 'c++ -DX -MD -MT a.o -MF a.o.d -o a.o -c /r/a.cc -MMD -MP -MQa.o -MFb.d -MTc.o' }
    assert_equal %w[c++ -DX -MM /r/a.cc], dependency_command(entry)
  end

  def test_the_includes_are_the_files_of_the_rule_of_make
    rule = "a.o: /r/Tests/a.cc ../x.H \\\n /r/y.H\n"
    assert_equal %w[Tests/a.cc x.H y.H], rule_files(rule, '/r/build', '/r')
  end

  # As GCC writes them: a space or a # after a backslash, and a $ as $$
  def test_the_paths_of_the_rule_of_make_are_read_without_their_escapes
    rule = "a.o: /r/a.cc ../d\\ ir/a\\ b.H /r/c\\#d.H \\\n /r/e$$f.H\n"
    assert_equal ['a.cc', 'd ir/a b.H', 'c#d.H', 'e$f.H'], rule_files(rule, '/r/build', '/r')
  end

  # The count of the report of main with options, where <root> is the
  # checkout, run in its directory dir. As in Full Analysis: cppcheck writes
  # the paths relative to the checkout, and the compile commands are those
  # of a build in it
  def count(options, dir = '.')
    Dir.mktmpdir do |root|
      build = File.join(root, 'build')
      Dir.mkdir(build)
      compiler = File.join(root, 'cc.rb')
      File.write(compiler, FAKE_COMPILER)
      entries = %w[Tests/a.cc Tests/b.cc Tests/c.cc third_party/z/d.cc].map do |source|
        path = File.join(root, source)
        { 'directory' => build, 'file' => path, 'command' => "ruby #{compiler} -I#{root} -o x.o -c #{path}" }
      end
      File.write(File.join(root, 'compile_commands.json'), JSON.generate(entries))
      File.write(File.join(root, 'cppcheck.xml'), REPORT.gsub("#{ROOT}/", ''))
      Dir.chdir(File.join(root, dir)) do
        files = %w[compile_commands.json report.md cppcheck.xml].map { |f| File.join(root, f) }
        options = options.map { |o| o.sub('<root>', root) }
        capture_io { main([*options, '--compile-commands', files[0], '--out', files[1], files[2]]) }
        File.read(files[1])[/^cppcheck analyzed.*/]
      end
    end
  end

  GAVE_UP_ONE = 'cppcheck analyzed 1 of 3 compile commands. It gave up 1: their sources include ' \
                'a place that it could not parse. The compiler could not list the includes of 1.'

  def test_the_report_counts_the_compile_commands_that_cppcheck_gave_up
    assert_equal GAVE_UP_ONE, count(%w[--ignore third_party])
  end

  # The root as the current directory, absolute, with a slash at its end, or
  # relative from the build
  def test_the_count_is_the_same_with_any_spelling_of_the_root
    assert_equal GAVE_UP_ONE, count(%w[--root . --ignore third_party])
    assert_equal GAVE_UP_ONE, count(%w[--root <root> --ignore third_party])
    assert_equal GAVE_UP_ONE, count(%w[--root <root>/ --ignore third_party])
    assert_equal GAVE_UP_ONE, count(%w[--root .. --ignore third_party], 'build')
  end

  # A directory to leave out of the count, relative to the root (also when
  # the report runs elsewhere) or absolute, with a slash at its end or not;
  # the root, or a directory that holds it, which leave out everything; and
  # one whose name begins that of another, which leaves out nothing
  def test_the_count_leaves_out_the_same_sources_with_any_spelling_of_the_directory
    all = 'cppcheck analyzed 1 of 4 compile commands. It gave up 2: their sources include ' \
          'a place that it could not parse. The compiler could not list the includes of 1.'
    assert_equal all, count([])
    assert_equal all, count(%w[--ignore Test --ignore third])
    assert_equal GAVE_UP_ONE, count(%w[--ignore third_party/])
    assert_equal GAVE_UP_ONE, count(%w[--ignore <root>/third_party])
    assert_equal GAVE_UP_ONE, count(%w[--ignore <root>/third_party/])
    assert_equal GAVE_UP_ONE, count(%w[--root .. --ignore third_party], 'build')
    none = 'cppcheck analyzed all the 0 compile commands.'
    assert_equal none, count(%w[--ignore .])
    assert_equal none, count(%w[--ignore <root>])
    assert_equal none, count(%w[--ignore <root>/..])
  end

  # A compile command that writes its dependencies to a file (-MD -MF), one
  # with -o joined to its file, and a source that includes a header with a
  # space in its path: cppcheck could not parse a place of each, and the
  # count must see the three, without writing those files
  def test_the_count_reads_the_rule_of_any_compile_command
    Dir.mktmpdir do |root|
      build = File.join(root, 'build')
      Dir.mkdir(build)
      compiler = File.join(root, 'cc.rb')
      File.write(compiler, FAKE_COMPILER)
      a = File.join(root, 'Tests/a.cc')
      e = File.join(root, 'Tests/e.cc')
      entries = [
        { 'directory' => build, 'file' => a,
          'command' => "ruby #{compiler} -MD -MT x.o -MF #{File.join(build, 'a.d')} -o x.o -c #{a}" },
        { 'directory' => build, 'file' => e, 'command' => "ruby #{compiler} -o x.o -c #{e}" },
        { 'directory' => build, 'file' => a, 'command' => "ruby #{compiler} -o#{File.join(build, 'y.o')} -c #{a}" }
      ]
      File.write(File.join(root, 'compile_commands.json'), JSON.generate(entries))
      space = <<~ERROR
        <error id="syntaxError" severity="error" msg="syntax error" verbose="syntax error" file0="Tests/e.cc">
            <location file="a b.H" line="3" column="1"/>
        </error>
      ERROR
      xml = LIMITS_ONLY.gsub("#{ROOT}/", '').sub('</errors>', "#{space}</errors>")
      File.write(File.join(root, 'cppcheck.xml'), xml)
      Dir.chdir(root) do
        capture_io { main(%w[--compile-commands compile_commands.json --out report.md cppcheck.xml]) }
        assert_includes File.read('report.md'),
                        'cppcheck analyzed 0 of 3 compile commands. It gave up 3: their sources include ' \
                        'a place that it could not parse.'
      end
      assert_empty Dir.children(build)
    end
  end

  def test_the_report_says_when_cppcheck_analyzed_all
    assert_equal 'cppcheck analyzed all the 5 compile commands.',
                 coverage_text(analyzed: 5, given_up: 0, unknown: 0)
    assert_equal 'cppcheck analyzed 4 of 5 compile commands. The compiler could not list the includes of 1.',
                 coverage_text(analyzed: 4, given_up: 0, unknown: 1)
    refute_includes markdown('2.13.0', findings), 'compile commands'
  end

  def test_the_notes_are_left_out
    assert_equal %w[passedByValue syntaxError uninitMemberVar], findings.map(&:id).sort
  end

  def test_the_paths_outside_the_root_are_kept
    assert_equal '/elsewhere/x.H', relative('/elsewhere/x.H', ROOT)
    assert_equal 'x.H', relative("#{ROOT}/x.H", "#{ROOT}/")
  end

  def test_the_report_lists_the_findings_and_apart_what_could_not_be_parsed
    text = markdown('2.13.0', findings)
    assert_includes text, '## cppcheck 2.13.0'
    assert_includes text, '2 finding(s); 1 place(s) that cppcheck could not parse.'
    findings_part, limits_part = text.split('### Places that cppcheck could not parse')
    row = "| warning | uninitMemberVar | `ahFunction.H:535` | " \
          "Member variable 'A::p' is not initialized. | `Tests/a.cc` and 1 more |"
    assert_includes findings_part, row
    assert_includes findings_part, "| `Examples/d.cc` |"
    assert_includes findings_part, 'a\\|b'
    refute_includes findings_part, 'syntaxError'
    assert_includes limits_part, '| syntaxError | `ah-concepts.H:178` | syntax error | `Examples/c.cc` |'
  end

  def test_the_findings_go_by_severity_the_gravest_first
    text = markdown('2.13.0', findings)
    assert_operator text.index('| warning |'), :<, text.index('| performance |')
  end

  def test_a_finding_fails_and_is_written_to_the_error_output
    status, text, err = run_main(REPORT)
    assert_equal 1, status
    assert_includes text, '### Findings'
    assert_includes err, 'ahFunction.H:535: warning: uninitMemberVar:'
  end

  def test_what_cppcheck_could_not_parse_does_not_fail
    status, text, = run_main(LIMITS_ONLY)
    assert_equal 0, status
    assert_includes text, '0 finding(s); 1 place(s)'
    refute_includes text, '### Findings'
  end

  def test_no_fail_writes_the_findings_and_exits_0
    status, text, = run_main(REPORT, '--no-fail')
    assert_equal 0, status
    assert_includes text, '### Findings'
  end

  def test_append_keeps_what_the_file_had
    Dir.mktmpdir do |dir|
      xml = File.join(dir, 'cppcheck.xml')
      File.write(xml, LIMITS_ONLY)
      out = File.join(dir, 'summary.md')
      File.write(out, "before\n")
      capture_io { main(['--out', out, '--append', xml]) }
      text = File.read(out)
      assert text.start_with?("before\n")
      assert_includes text, '## cppcheck 2.13.0'
    end
  end
end
