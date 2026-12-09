#!/usr/bin/env ruby
# frozen_string_literal: true

require 'fileutils'
require 'minitest/autorun'
require 'open3'
require 'tmpdir'
require_relative 'ci_strict_aliasing_warnings'

# Tests of the gate of the casts that may break the rules of strict
# aliasing: of its parts, on texts, and of the whole of it, on small trees
# that the compiler of the machine compiles
class TestCiStrictAliasingWarnings < Minitest::Test
  include StrictAliasingWarnings

  SCRIPT = File.join(__dir__, 'ci_strict_aliasing_warnings.rb')
  CXX = ENV.fetch('CXX', 'g++')

  # A header with a cast of each kind: one that GCC warns of at the level 1
  # only, as those that the library had, and one, to char, that it does not
  # warn of
  HEADER = <<~CPP
    #ifndef LINKS_H
    #define LINKS_H
    struct Link
    {
      Link * next = nullptr;
      Link *& get_next() { return next; }
    };
    struct Node : Link { int data = 0; };
    inline Node *& next_of(Link & link)
    {
      return reinterpret_cast<Node *&>(link.get_next());
    }
    inline char * bytes_of(Link & link)
    {
      return reinterpret_cast<char *>(&link);
    }
    #endif
  CPP
  PUN = 'return reinterpret_cast<Node *&>(link.get_next());'
  PUN_LINE = 11
  USER = "#include <links.H>\nint main() { Link l; return next_of(l) == nullptr ? bytes_of(l)[0] : 1; }\n"
  CLEAN = "int main() { return 0; }\n"

  def tree(files)
    Dir.mktmpdir do |root|
      files.each do |path, text|
        FileUtils.mkdir_p(File.dirname(File.join(root, path)))
        File.write(File.join(root, path), text)
      end
      yield root
    end
  end

  def allowed_file(root, *entries)
    FileUtils.mkdir_p(File.join(root, 'scripts'))
    File.write(File.join(root, ALLOWED), "# the allowed places\n\n#{entries.join("\n")}\n")
  end

  # The gate on a tree: its exit status and what it prints
  def gate(root, *args, env: {})
    out, status = Open3.capture2e(env, 'ruby', SCRIPT, '--root', root, '--cxx', CXX, '--jobs', '2', *args)
    [status.exitstatus, out]
  end

  def compiler?
    _, status = Open3.capture2e(CXX, '--version')
    status.success?
  rescue Errno::ENOENT
    false
  end

  def test_it_reads_the_places_that_the_compiler_warns_of
    output = <<~OUT
      /src/htlist.H: In instantiation of 'T& f() [with T = int]':
      /src/Tests/a.cc:10:3:   required from here
      /src/htlist.H:346:12: warning: dereferencing type-punned pointer might break strict-aliasing rules [-Wstrict-aliasing]
        346 |     return reinterpret_cast<Snodenc *&>(Slinknc::get_next());
            |            ^~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
      /src/Tests/a.cc:12:7: warning: unused variable 'x' [-Wunused-variable]
      /src/htlist.H:346:12: warning: dereferencing type-punned pointer might break strict-aliasing rules [-Wstrict-aliasing]
      /src/Tests/a.cc:20:9: warning: dereferencing type-punned pointer will break strict-aliasing rules [-Wstrict-aliasing]
      /usr/include/x.h:3:1: warning: dereferencing type-punned pointer might break strict-aliasing rules [-Wstrict-aliasing]
      /src/Tests/a.cc:30:1: error: 'y' was not declared in this scope
    OUT
    assert_equal [['htlist.H', 346], ['Tests/a.cc', 20], ['/usr/include/x.h', 3]], warned(output, '/src')
    assert_empty warned("a.cc:1:1: warning: unused [-Wunused]\n", '/src')
  end

  def test_the_text_of_a_place_has_no_indentation_and_single_spaces
    tree('a.H' => "int x;\n\t  return   reinterpret_cast<A *>(\n      p);\n") do |root|
      assert_equal 'return reinterpret_cast<A *>(', text_of(root, 'a.H', 2)
      assert_equal 'int x;', text_of(root, 'a.H', 1)
      assert_equal '', text_of(root, 'a.H', 9)
      assert_equal '', text_of(root, 'missing.H', 1)
    end
  end

  def test_it_reads_the_list_of_allowed_places
    tree({}) do |root|
      allowed_file(root, 'a.H | return  f(p); | a member to its object', '# a comment', '',
                   'b.H | g(q); | bytes', 'b.H | g(q); | bytes, again')
      entries, problems = read_allowed(File.join(root, ALLOWED))
      assert_equal({ ['a.H', 'return f(p);'] => 1, ['b.H', 'g(q);'] => 2 }, entries)
      assert_empty problems
    end
  end

  def test_an_entry_without_its_three_parts_is_a_problem
    tree({}) do |root|
      allowed_file(root, 'a.H | f(p);', 'b.H', 'c.H | h(r); | ', 'd.H |  | no text')
      entries, problems = read_allowed(File.join(root, ALLOWED))
      assert_empty entries
      assert_equal 4, problems.size
      assert_match(/:3: an entry is/, problems.first)
    end
  end

  def test_a_place_is_allowed_by_its_file_and_the_text_of_its_line
    tree('a.H' => "one\n  two  words\nthree\n", 'b.H' => "one\ntwo words\n") do |root|
      allowed = { ['a.H', 'two words'] => 1 }
      assert_equal [[], []], compare([['a.H', 2]], allowed, root)
      # another line of the same file, and the same text in another file
      assert_equal [[['a.H', 3, 'three']], []], compare([['a.H', 2], ['a.H', 3]], allowed, root)
      assert_equal [[['b.H', 2, 'two words']], []], compare([['a.H', 2], ['b.H', 2]], allowed, root)
      assert_equal [[['b.H', 2, 'two words']], [['a.H', 'two words', 1]]], compare([['b.H', 2]], allowed, root)
    end
  end

  def test_the_line_of_a_place_may_move
    allowed = { ['a.H', 'the cast'] => 1 }
    tree('a.H' => "the cast\n") { |root| assert_equal [[], []], compare([['a.H', 1]], allowed, root) }
    tree('a.H' => "\n\n\nthe cast\n") { |root| assert_equal [[], []], compare([['a.H', 4]], allowed, root) }
  end

  def test_each_entry_allows_one_line_with_its_text
    tree('a.H' => "the cast\nother\nthe cast\nthe cast\n") do |root|
      places = [['a.H', 1], ['a.H', 3], ['a.H', 4]]
      assert_equal [[['a.H', 3, 'the cast'], ['a.H', 4, 'the cast']], []],
                   compare(places, { ['a.H', 'the cast'] => 1 }, root)
      assert_equal [[['a.H', 4, 'the cast']], []], compare(places, { ['a.H', 'the cast'] => 2 }, root)
      assert_equal [[], []], compare(places, { ['a.H', 'the cast'] => 3 }, root)
      assert_equal [[], [['a.H', 'the cast', 1]]], compare(places, { ['a.H', 'the cast'] => 4 }, root)
    end
  end

  def test_an_entry_that_is_not_warned_of_is_left_over
    tree('a.H' => "the cast\n") do |root|
      allowed = { ['a.H', 'the cast'] => 2, ['gone.H', 'old'] => 1 }
      assert_equal [[], [['a.H', 'the cast', 1], ['gone.H', 'old', 1]]], compare([['a.H', 1]], allowed, root)
      assert_equal [[], [['a.H', 'the cast', 2], ['gone.H', 'old', 1]]], compare([], allowed, root)
    end
  end

  def test_the_sources_are_the_tests_and_the_examples
    tree('Tests/b.cc' => '', 'Tests/a.cc' => '', 'Tests/a.H' => '', 'Examples/x.C' => '', 'Examples/y.cc' => '',
         'Examples/z.txt' => '', 'a.cc' => '', 'Tests/fuzz/f.cc' => '') do |root|
      assert_equal %w[Examples/x.C Examples/y.cc Tests/a.cc Tests/b.cc], sources(root)
    end
  end

  def test_a_tree_without_casts_passes
    skip "no #{CXX}" unless compiler?
    tree('Tests/a.cc' => CLEAN, 'Examples/b.C' => CLEAN) do |root|
      allowed_file(root)
      status, out = gate(root)
      assert_equal 0, status, out
      assert_match(/2 files through .*, 0 places warned of, 0 allowed/, out)
      assert_match(/^\[ok\]/, out)
    end
  end

  def test_a_cast_that_is_not_allowed_fails_and_one_to_char_does_not
    skip "no #{CXX}" unless compiler?
    tree('links.H' => HEADER, 'Tests/a.cc' => USER, 'Examples/b.cc' => USER) do |root|
      allowed_file(root)
      status, out = gate(root)
      assert_equal 1, status, out
      assert_match(/^\[fail\] links\.H:#{PUN_LINE}: a cast that may break the rules of strict aliasing: #{Regexp.escape(PUN)}$/,
                   out)
      assert_equal 1, out.scan('[fail]').size, out
      refute_match(/^\[ok\]/, out)
    end
  end

  def test_an_allowed_cast_passes_wherever_its_line_is
    skip "no #{CXX}" unless compiler?
    ["", "\n\n// two more lines\n"].each do |above|
      tree('links.H' => above + HEADER, 'Tests/a.cc' => USER) do |root|
        allowed_file(root, "links.H | #{PUN} | it is the test")
        status, out = gate(root)
        assert_equal 0, status, out
        assert_match(/1 places warned of, 1 allowed/, out)
      end
    end
  end

  def test_an_entry_that_is_not_warned_of_fails_the_whole_run_only
    skip "no #{CXX}" unless compiler?
    tree('links.H' => HEADER, 'Tests/a.cc' => USER, 'Tests/clean.cc' => CLEAN) do |root|
      allowed_file(root, "links.H | #{PUN} | it is the test", 'gone.H | old(cast); | it was removed')
      status, out = gate(root)
      assert_equal 1, status, out
      assert_match(/^\[fail\] .*no warning any more for 1 of 'gone\.H \| old\(cast\);': remove the entry$/, out)
      assert_equal 1, out.scan('[fail]').size, out

      # with files, the entries that they do not reach are not left over
      status, out = gate(root, File.join(root, 'Tests/clean.cc'))
      assert_equal 0, status, out
      assert_match(/1 files through/, out)
    end
  end

  def test_a_file_that_does_not_compile_fails
    skip "no #{CXX}" unless compiler?
    tree('Tests/a.cc' => "int main() { return missing; }\n", 'Tests/b.cc' => CLEAN) do |root|
      allowed_file(root)
      status, out = gate(root)
      assert_equal 1, status, out
      assert_match(%r{^\[fail\] Tests/a\.cc does not compile, so it shows no warning: .*missing}, out)
      assert_equal 1, out.scan('[fail]').size, out
    end
  end

  def test_the_casts_of_a_file_that_does_not_compile_are_told_too
    skip "no #{CXX}" unless compiler?
    broken = "#include <links.H>\nint main() { Link l; return next_of(l) == nullptr ? missing : 1; }\n"
    tree('links.H' => HEADER, 'Tests/a.cc' => broken) do |root|
      allowed_file(root)
      status, out = gate(root)
      assert_equal 1, status, out
      assert_match(%r{^\[fail\] Tests/a\.cc does not compile}, out)
      assert_match(/^\[fail\] links\.H:#{PUN_LINE}: a cast that may break/, out)
    end
  end

  # The file that did not compile may be the one that reaches the entry
  def test_no_entry_is_left_over_when_a_file_does_not_compile
    skip "no #{CXX}" unless compiler?
    tree('links.H' => HEADER, 'Tests/a.cc' => "int main() { return missing; }\n") do |root|
      allowed_file(root, "links.H | #{PUN} | it is the test")
      status, out = gate(root)
      assert_equal 1, status, out
      assert_match(%r{^\[fail\] Tests/a\.cc does not compile}, out)
      assert_equal 1, out.scan('[fail]').size, out
    end
  end

  def test_a_file_whose_optional_package_is_missing_is_left_out
    skip "no #{CXX}" unless compiler?
    file = OPTIONAL.keys.first
    tree(file => "#include <not_installed.h>\n", 'Tests/b.cc' => CLEAN) do |root|
      allowed_file(root)
      status, out = gate(root, env: { 'PKG_CONFIG' => 'false' })
      assert_equal 0, status, out
      assert_match(/^\[skip\] #{Regexp.escape(file)}: #{Regexp.escape(OPTIONAL[file])} is not installed$/, out)
      assert_match(/1 files through/, out)

      # with the package, the file is compiled with the options that it gives
      status, out = gate(root, env: { 'PKG_CONFIG' => 'true' })
      assert_equal 1, status, out
      assert_match(/^\[fail\] #{Regexp.escape(file)} does not compile/, out)
    end
  end

  # The file left out may be the only one that reaches the entry, as the one
  # that does not compile may
  def test_no_entry_is_left_over_when_a_file_is_left_out
    skip "no #{CXX}" unless compiler?
    file = OPTIONAL.keys.first
    tree('links.H' => HEADER, file => USER, 'Tests/b.cc' => CLEAN) do |root|
      allowed_file(root, "links.H | #{PUN} | it is the test")
      status, out = gate(root, env: { 'PKG_CONFIG' => 'false' })
      assert_equal 0, status, out
      assert_match(/^\[skip\] #{Regexp.escape(file)}: /, out)
      assert_match(/^\[note\] .*with a file left out, an entry that is not warned of is not an error$/, out)
      refute_match(/no warning any more/, out)

      # with files, entries are never looked for, so that there is no note
      status, out = gate(root, File.join(root, file), env: { 'PKG_CONFIG' => 'false' })
      assert_equal 0, status, out
      refute_match(/^\[note\]/, out)

      # with the package, the file reaches the entry
      status, out = gate(root, env: { 'PKG_CONFIG' => 'true' })
      assert_equal 0, status, out
      assert_match(/2 files through .*, 1 places warned of, 1 allowed/, out)
      refute_match(/^\[note\]/, out)
    end
  end

  # With its catalogs installed, GCC writes its diagnostics in the language of
  # the locale, "aviso:" in Spanish: a compiler that does so unless it runs in
  # the C locale
  FAKE_GCC = <<~RUBY
    #!/usr/bin/env ruby
    if ENV['LC_ALL'] == 'C'
      warn 'links.H:#{PUN_LINE}:12: warning: dereferencing type-punned pointer might break strict-aliasing rules [-Wstrict-aliasing]'
    else
      warn 'links.H:#{PUN_LINE}:12: aviso: la dereferencia de punteros ‘type-punned’ puede romper las reglas de alias estricto [-Wstrict-aliasing]'
    end
  RUBY

  def test_the_compiler_runs_in_the_c_locale
    tree('links.H' => HEADER, 'Tests/a.cc' => USER, 'gcc-es' => FAKE_GCC) do |root|
      File.chmod(0o755, File.join(root, 'gcc-es'))
      allowed_file(root)
      status, out = gate(root, '--cxx', File.join(root, 'gcc-es'),
                         env: { 'LC_ALL' => 'es_ES.UTF-8', 'LANG' => 'es_ES.UTF-8', 'LANGUAGE' => 'es' })
      assert_equal 1, status, out
      assert_match(/^\[fail\] links\.H:#{PUN_LINE}: a cast that may break the rules of strict aliasing: /, out)
    end
  end

  def test_a_malformed_list_fails
    skip "no #{CXX}" unless compiler?
    tree('Tests/a.cc' => CLEAN) do |root|
      allowed_file(root, 'links.H | no reason')
      status, out = gate(root)
      assert_equal 1, status, out
      assert_match(/an entry is 'file \| text of the line \| why it is allowed'/, out)
    end
  end

  # The list of the repository names lines that exist, each with its reason
  def test_the_list_of_the_repository_is_well_formed
    root = File.expand_path('..', __dir__)
    entries, problems = read_allowed(File.join(root, ALLOWED))
    assert_empty problems
    entries.each_key do |file, text|
      lines = File.readlines(File.join(root, file), encoding: 'utf-8').map { |l| l.strip.gsub(/\s+/, ' ') }
      assert_includes lines, text, "#{file} has no line '#{text}'"
    end
    assert_operator entries.values.sum, :<=, 4, 'the list of allowed places only shrinks'
  end
end
