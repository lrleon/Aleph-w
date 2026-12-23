#!/usr/bin/env ruby

require 'minitest/autorun'
require 'tmpdir'
require_relative 'ci_policy_checks'

class TestCiPolicyChecks < Minitest::Test
  def test_cpp_token_stream_ignores_comments_and_whitespace
    code = <<~CPP
      // This is a line comment
      #include <iostream>
      /* This is a 
         block comment */
      int main() {
        return 0; // exit
      }
    CPP
    
    expected = ["#", "include", "<", "iostream", ">", "int", "main", "(", ")", "{", "return", "0", ";", "}"]
    assert_equal expected.join("\n"), cpp_token_stream(code)
  end

  def test_cpp_token_stream_preserves_literals
    code = 'const char* s = "hello world"; char c = \'a\';'
    tokens = cpp_token_stream(code).split("\n")
    assert_includes tokens, '"hello world"'
    assert_includes tokens, "'a'"
  end

  def test_cpp_token_stream_raw_string_literal
    code = 'const char* s = R"(hello\nworld)";'
    tokens = cpp_token_stream(code).split("\n")
    assert_includes tokens, 'R"(hello\nworld)"'
    refute_includes tokens, 'hello'
  end

  def test_cpp_token_stream_raw_string_with_custom_delimiter
    code = 'const char* s = R"delim(x"y)delim";'
    tokens = cpp_token_stream(code).split("\n")
    assert_includes tokens, 'R"delim(x"y)delim"'
    refute_includes tokens, '"y'
  end

  # The prefix of a raw literal is not an identifier: the literal stays
  # whole, and what it holds is not code
  def test_cpp_token_stream_prefixed_raw_string_literals
    %w[u8R uR UR LR].each do |prefix|
      code = "auto s = #{prefix}\"tag(\" std::vector )tag\";\nint x;\n"
      tokens = cpp_token_stream(code).split("\n")
      assert_includes tokens, "#{prefix}\"tag(\" std::vector )tag\"", prefix
      assert_equal %w[; int x ;], tokens.last(4), prefix
      assert_empty std_uses(code), prefix
    end
  end

  def test_header_has_code_changes_identical
    path = "test.H"
    before = "origin/main"
    content = "void foo();"
    
    def_mock_git_show({ "#{before}:#{path}" => content }) do
      def_mock_file_read({ path => content }) do
        refute header_has_code_changes?(before, path), "Identical files should NOT be counted as code changes"
      end
    end
  end

  def test_header_has_code_changes_whitespace_only
    path = "test.H"
    before = "origin/main"
    old_content = "void foo();"
    new_content = "  void   foo ( ) ; "
    
    def_mock_git_show({ "#{before}:#{path}" => old_content }) do
      def_mock_file_read({ path => new_content }) do
        refute header_has_code_changes?(before, path), "Whitespace-only changes should NOT be counted as code changes"
      end
    end
  end

  def test_header_has_code_changes_doc_only
    path = "test.H"
    before = "origin/main"
    
    old_content = <<~CPP
      /** @brief Old doc */
      void foo();
    CPP
    
    new_content = <<~CPP
      /** @brief New doc
          Extended explanation */
      void foo();
    CPP
    
    def_mock_git_show({ "#{before}:#{path}" => old_content }) do
      def_mock_file_read({ path => new_content }) do
        refute header_has_code_changes?(before, path), "Doc-only changes should NOT be counted as code changes"
      end
    end
  end

  def test_header_has_code_changes_real_code
    path = "test.H"
    before = "origin/main"
    
    old_content = "void foo();"
    new_content = "void foo(int x);"
    
    def_mock_git_show({ "#{before}:#{path}" => old_content }) do
      def_mock_file_read({ path => new_content }) do
        assert header_has_code_changes?(before, path), "Real code changes SHOULD be counted as code changes"
      end
    end
  end

  def test_header_has_code_changes_rename_no_code_change
    old_path = "old.H"
    new_path = "new.H"
    before = "origin/main"
    content = "void foo();"
    
    def_mock_git_show({ "#{before}:#{old_path}" => content }) do
      def_mock_file_read({ new_path => content }) do
        refute header_has_code_changes?(before, new_path, old_path), "Rename with NO code changes should NOT be counted as code changes"
      end
    end
  end

  def test_header_has_code_changes_rename_with_code_change
    old_path = "old.H"
    new_path = "new.H"
    before = "origin/main"
    old_content = "void foo();"
    new_content = "void bar();"
    
    def_mock_git_show({ "#{before}:#{old_path}" => old_content }) do
      def_mock_file_read({ new_path => new_content }) do
        assert header_has_code_changes?(before, new_path, old_path), "Rename WITH code changes SHOULD be counted as code changes"
      end
    end
  end

  def test_header_has_code_changes_new_header_doc_only
    path = "new.H"
    before = "origin/main"
    
    content = <<~CPP
      /** @brief New header with only docs */
    CPP
    
    def_mock_git_show({}) do
      def_mock_file_read({ path => content }) do
        refute header_has_code_changes?(before, path), "A new header with ONLY docs should NOT require tests"
      end
    end
  end

  def test_header_has_code_changes_new_header_with_code
    path = "new.H"
    before = "origin/main"
    
    content = "void bar();"
    
    def_mock_git_show({}) do
      def_mock_file_read({ path => content }) do
        assert header_has_code_changes?(before, path), "A new header with CODE should require tests"
      end
    end
  end

  def test_changed_files_parses_rename
    def_mock_run(["", "b0\n", "R100\told.H\tnew.H\n"]) do
      result = changed_files('main')
      assert_equal 1, result.size
      assert_equal 'R', result[0][:status]
      assert_equal 'old.H', result[0][:old_path]
      assert_equal 'new.H', result[0][:path]
    end
  end

  def test_changed_files_parses_copy
    def_mock_run(["", "b0\n", "C100\tsrc.H\tdst.H\n"]) do
      result = changed_files('main')
      assert_equal 1, result.size
      assert_equal 'C', result[0][:status]
      assert_equal 'src.H', result[0][:old_path]
      assert_equal 'dst.H', result[0][:path]
    end
  end

  def test_changed_files_parses_added
    def_mock_run(["", "b0\n", "A\tnew.H\n"]) do
      result = changed_files('main')
      assert_equal 1, result.size
      assert_equal 'A', result[0][:status]
      assert_equal 'new.H', result[0][:path]
    end
  end

  def test_changed_files_parses_multiple_entries
    git_output = "A\tadded.H\nM\tmodified.cc\nR090\told.H\tnew.H\nC100\tsrc.cc\tdst.cc\n"
    def_mock_run(["", "b0\n", git_output]) do
      result = changed_files('main')
      assert_equal 4, result.size
      assert_equal 'new.H',    result[2][:path]
      assert_equal 'old.H',    result[2][:old_path]
      assert_equal 'dst.cc',   result[3][:path]
      assert_equal 'src.cc',   result[3][:old_path]
    end
  end

  def test_std_uses_counts_the_code_only
    code = <<~CPP
      // std::vector in a comment
      /* std::sort in a block */
      const char * s = "std::map in a literal";
      std::vector<int> a;  std::vector<std::pair<int, int>> b;
      std::array<int, 3> c;
      void f() { std::sort(a.begin(), a.end()); }
      std::set<int> d;  // std-interop: what the standard library takes
      ::std::deque<int> e;
    CPP
    assert_equal({ 'vector' => 2, 'sort' => 1, 'deque' => 1 }, std_uses(code))
  end

  def test_added_std_uses_reports_what_a_file_adds
    path = 'tpl_x.H'
    before = 'origin/main'
    old_content = "std::vector<int> a;\nstd::vector<int> b;\n"
    new_content = "std::vector<int> b;\nstd::vector<int> a;\nstd::vector<int> c;\n" \
                  "void f() { std::sort(p, q); }\n"
    def_mock_git_show({ "#{before}:#{path}" => old_content }) do
      def_mock_file_read({ path => new_content }) do
        assert_equal({ 'vector' => 1, 'sort' => 1 }, added_std_uses(before, path))
      end
    end
  end

  def test_added_std_uses_ignores_moved_and_removed_uses
    path = 'tpl_x.H'
    before = 'origin/main'
    old_content = "std::vector<int> a;\nstd::sort(p, q);\n"
    new_content = "void g();\nstd::vector<int> a;\n"
    def_mock_git_show({ "#{before}:#{path}" => old_content }) do
      def_mock_file_read({ path => new_content }) do
        assert_empty added_std_uses(before, path)
      end
    end
  end

  def test_added_std_uses_of_a_new_and_of_a_renamed_file
    before = 'origin/main'
    code = "std::map<int, int> m;\n"
    def_mock_git_show({ "#{before}:old.H" => code }) do
      def_mock_file_read({ 'new.H' => code, 'fresh.H' => code }) do
        assert_empty added_std_uses(before, 'new.H', 'old.H')
        assert_equal({ 'map' => 1 }, added_std_uses(before, 'fresh.H'))
      end
    end
  end

  def test_std_checked_library_files
    assert std_checked_library_file?('tpl_net.H')
    assert std_checked_library_file?('aleph-graph.C')
    refute std_checked_library_file?('Tests/tpl_net_test.cc')
    refute std_checked_library_file?('benchmarks/ca/bench_support.H')
    refute std_checked_library_file?('ah-convert.H')
    refute std_checked_library_file?('README.md')
  end

  def test_std_checked_test_files
    assert std_checked_test_file?('Tests/tpl_net_test.cc')
    assert std_checked_test_file?('Tests/moved_from.H')
    refute std_checked_test_file?('Tests/ah-stl-zip_test.cc')
    refute std_checked_test_file?('Tests/ah_convert_composition_test.cc')
    refute std_checked_test_file?('tpl_net.H')
    refute std_checked_test_file?('Examples/dijkstra_example.cc')
    refute std_checked_test_file?('Tests/CMakeLists.txt')
  end

  def test_a_test_adds_only_what_it_did_not_have
    path = 'Tests/x_test.cc'
    old_content = "std::vector<int> a;\nstd::vector<int> b;\n"
    new_content = old_content + "std::vector<int> c;\n" \
                  "std::sort(a.begin(), a.end()); // std-interop: an independent oracle\n"
    def_mock_git_show({ "origin/main:#{path}" => old_content }) do
      def_mock_file_read({ path => new_content }) do
        assert_equal({ 'vector' => 1 }, added_std_uses('origin/main', path))
      end
    end
  end

  # What each file had before comes from the merge base of HEAD and the
  # base, not from the tip of the base: the merge that the CI checks out, of
  # an event before master moved, adds nothing by changing an assertion in a
  # test whose master then dropped one of its std::vector
  def test_the_merge_of_an_event_before_master_moved_adds_nothing
    in_a_repository_whose_master_moved do |git, c|
      git.call('switch', '-q', '--detach', c[:b0])
      git.call('merge', '-q', '--no-ff', '-m', 'merge', c[:assertion])
      assert_equal ['Tests/x_test.cc'], changed_files('master').map { |d| d[:path] }
      assert_empty added_std_uses(merge_base('master'), 'Tests/x_test.cc')
    end
  end

  # Nor does the head of that pull request, behind master
  def test_the_head_of_a_pull_request_behind_master_adds_nothing
    in_a_repository_whose_master_moved do |git, c|
      git.call('switch', '-q', '--detach', c[:assertion])
      assert_equal ['Tests/x_test.cc'], changed_files('master').map { |d| d[:path] }
      assert_empty added_std_uses(merge_base('master'), 'Tests/x_test.cc')
    end
  end

  # And a std::vector that a pull request adds there counts once, not with
  # the one that master dropped
  def test_a_use_added_before_master_moved_counts_once
    in_a_repository_whose_master_moved do |git, c|
      git.call('switch', '-q', '--detach', c[:b0])
      git.call('merge', '-q', '--no-ff', '-m', 'merge', c[:addition])
      changed_files('master')
      assert_equal({ 'vector' => 1 }, added_std_uses(merge_base('master'), 'Tests/x_test.cc'))
    end
  end

  def test_long_uses_counts_the_long_of_the_code_only
    code = <<~CPP
      // long in a comment
      /* long in a block */
      const char * s = "long in a literal";
      long a;  unsigned long b;  long int c;  long unsigned d;
      long long e;  unsigned long long f;  long long int g;  long double h;
      const long & i = a;  auto j = static_cast<long>(e);  Array<long> k;
      long n = mpz_get_si(z);  // long-interop: what GMP gives
      int longer;  int to_long;  auto x = 5l;  auto y = 5L;
    CPP
    assert_equal 7, long_uses(code)
  end

  def test_long_uses_tells_long_from_long_long_and_from_long_double
    assert_equal 0, long_uses('')
    assert_equal 1, long_uses('long')
    assert_equal 0, long_uses('long long')
    assert_equal 0, long_uses('long double')
    assert_equal 0, long_uses('long /* a comment between the two */ long m; long /* and here */ double q;')
    assert_equal 2, long_uses('void f(long, long);')
    assert_equal 2, long_uses('long a; long b;')
    assert_equal 1, long_uses('long long a; long b;')
    assert_equal 1, long_uses('long a; long long b;')
    assert_equal 1, long_uses('unsigned long long a; unsigned long b;')
    assert_equal 1, long_uses('long double a; long b; double c;')
  end

  def test_long_uses_counts_a_type_with_its_specifiers_in_another_order_or_in_two_lines
    assert_equal 0, long_uses('unsigned long long a; long long unsigned b; long long int c;')
    assert_equal 2, long_uses('long unsigned long a;')
    assert_equal 2, long_uses('long int long a;')
    assert_equal 2, long_uses('long const long a;')
    assert_equal 1, long_uses('double long a;')
    assert_equal 2, long_uses("long\nlong a;")
    assert_equal 2, long_uses("unsigned long // a comment and a line break between the two\n  long a;")
    assert_equal 1, long_uses("long\ndouble a;")
    # A comment of two lines between the two words is a line break too
    assert_equal 2, long_uses("long /* a comment\n   of two lines */ long a;")
    assert_equal 1, long_uses("long /* a comment\n   of two lines */ double a;")
  end
  
  def test_long_uses_counts_the_long_that_ends_a_directive
    assert_equal 1, long_uses("#define ALEPH_INDEX long\nlong long wide = 0;\n")
    assert_equal 2, long_uses("#define ALEPH_INDEX long\nlong narrow = 0;\n")
    assert_equal 1, long_uses("#define ALEPH_COUNT unsigned long\n\n// The mean of them\ndouble mean = 0;\n")
    assert_equal 2, long_uses("#define ALEPH_INDEX long\nconst long limit = 0;\n")
    assert_equal 0, long_uses("#define ALEPH_WIDE long long\nlong double x = 0;\n")
  end
  
  def test_the_counts_take_a_literal_with_line_breaks_as_one_token
    literal = "R\"(\nlong\nstd\n:\n:\nvector\n)\""
    assert_equal 0, long_uses("const char * s = #{literal};")
    assert_empty std_uses("const char * s = #{literal};")
    assert_equal [literal], cpp_tokens(literal)
    assert_equal 1, long_uses("long n = sizeof(#{literal});")
    assert_equal({ 'vector' => 1 }, std_uses("std::vector<char> v(sizeof(#{literal}));"))
    assert_equal 0, long_uses("const char * s = \"a \\\nlong\\\nb\";")
  end
  
  def test_cpp_scan_gives_the_line_of_each_token_and_of_each_line_comment
    code = "a /* x\n y */ b // one\n\nR\"(\n// in it\n)\" c // two\n\"p\\\nq\" d /* // none */\n"
    tokens, lines, comments = cpp_scan(code)
    assert_equal ['a', 'b', "R\"(\n// in it\n)\"", 'c', "\"p\\\nq\"", 'd'], tokens
    assert_equal [0, 1, 3, 5, 6, 7], lines
    assert_equal({ 1 => '// one', 5 => '// two' }, comments)
    assert_equal tokens, cpp_tokens(code)
    assert_equal [[], [], {}], cpp_scan('')
    assert_equal [[], [], { 0 => '// only a comment' }], cpp_scan('// only a comment')
    assert_equal [['a'], [0], {}], cpp_scan("a /* a block comment\nthat does not end")
  end
  
  def test_the_counts_leave_the_delimiter_of_a_raw_literal_in_a_marked_line_as_it_is
    # The case of the review of #275: the literal closes in a line with the marker, and has a quote
    literal = "R\"long(\n\"\n)long\""
    code = "const char * s = #{literal}; long exempt; // long-interop: an outside API\nlong counted;\n"
    assert_equal 1, long_uses(code)
    assert_includes cpp_tokens(code), literal
    assert_equal 1, long_uses(code.sub("\n\"\n", "\n"))
    literal = "R\"std::(\n\"\n)std::\""
    code = "const char * s = #{literal}; std::vector<int> exempt; // std-interop: an outside API\n" \
           "std::list<int> counted;\n"
    assert_equal({ 'list' => 1 }, std_uses(code))
    # and it opens in a line that reads as one with the marker
    assert_equal 2, long_uses("const char * s = R\"long( // long-interop: why\n\" )long\"; long a;\nlong b;\n")
    assert_equal({ 'vector' => 1, 'list' => 1 },
                 std_uses("const char * s = R\"std::( // std-interop: why\n\" )std::\"; std::vector<int> a;\n" \
                          "std::list<int> b;\n"))
  end
  
  def test_a_quoted_literal_ends_with_its_line
    # A quote that opens no literal takes the rest of its line, and no more
    assert_equal ['#', 'error', 'can', "'t be alone", 'long', 'a', ';'], cpp_tokens("#error can't be alone\nlong a;\n")
    assert_equal 2, long_uses("#error can't be alone\nlong a;\nchar c = 'x';\nlong b;\n")
    assert_equal 1, long_uses("#if 0\nit doesn't matter\n#endif\nlong a;\n")
    assert_equal({ 'vector' => 2 },
                 std_uses("#error can't be alone\nstd::vector<int> a;\nchar c = 'x';\nstd::vector<int> b;\n"))
    assert_equal ['s', '=', '"it has no end', 'long', 'a', ';'], cpp_tokens("s = \"it has no end\nlong a;\n")
    assert_equal 1, long_uses("const char * s = \"it has no end\nlong a;\n")
    # A backslash before the line break continues the literal, whatever ends the line
    assert_equal ["\"a\\\nb\"", 'c'], cpp_tokens("\"a\\\nb\" c")
    assert_equal ["\"a\\\nb\"", 'c'], cpp_tokens("\"a\\\r\nb\" c")
    assert_equal ["\"a\\\nb\"", 'c'], cpp_tokens("\"a\\\rb\" c")
    assert_equal ["'\\\n'", 'c'], cpp_tokens("'\\\n' c")
    assert_equal ["'\\\n'", 'c'], cpp_tokens("'\\\r\n' c")
    assert_equal ["'\\\n'", 'c'], cpp_tokens("'\\\r' c")
    # An escaped quote does not end it, and an escaped backslash does not escape the quote
    assert_equal ["'\\''", "\"a\\\"b\"", "\"c\\\\\"", 'd'], cpp_tokens("'\\'' \"a\\\"b\" \"c\\\\\" d")
    # The literal that the text cuts is one token
    assert_equal ["\"abc\\"], cpp_tokens("\"abc\\")
    assert_equal ["'a\\"], cpp_tokens("'a\\")
    assert_equal ['"abc'], cpp_tokens('"abc')
  end
  
  def test_a_carriage_return_ends_a_line_alone_and_before_a_line_feed
    # As GCC and Clang read it: a comment, a directive and the line of a marker end there
    assert_equal 2, long_uses("long a; // a note\rlong b;\n")
    assert_equal 2, long_uses("// a comment\rlong a;\rlong b;\r")
    assert_equal 1, long_uses("#define ALEPH_INDEX long\rdouble mean = 0;\n")
    assert_equal 1, long_uses("long a;\rlong b; // long-interop: why\n")
    assert_equal 0, long_uses("long a; // long-interop: why\r")
    assert_equal({ 'vector' => 1 }, std_uses("int x; // a note\rstd::vector<int> v;\n"))
    assert_empty std_uses("std::vector<int> v; // std-interop: why\r")
    # and with a line feed after it, it is one line end, as before
    assert_equal 2, long_uses("long a; // a note\r\nlong b;\r\n")
    assert_equal 1, long_uses("long a;\r\nlong b; // long-interop: why\r\n")
    # The lines of the tokens and of the comments count each line end once
    assert_equal [%w[a b c], [0, 1, 4], { 2 => '// x' }], cpp_scan("a\rb\r\n// x\r\rc")
    assert_equal [["R\"(\n\n)\"", 'd'], [0, 2], {}], cpp_scan("R\"(\r\r\n)\" d")
  end
  
  def test_an_identifier_is_one_token_whatever_its_letters
    # The case of the review of #275: a letter that is not ASCII, or a universal character name, glued to
    # the word makes another name
    assert_equal 0, long_uses("int long\u00E9 = 0;")
    assert_equal 0, long_uses("int \u00E9long = 0;")
    assert_equal 0, long_uses("int long\\u00E9 = 0; int \\u00E9long = 0;")
    assert_equal 0, long_uses("int long\\U000000E9 = 0;")
    assert_equal ['int', "long\u00E9", '=', '0', ';'], cpp_tokens("int long\u00E9 = 0;")
    assert_equal 1, long_uses('long n;')
    # A digit of another script and a mark go on with a name, and do not start one
    assert_equal 0, long_uses("int long\u0663 = 0; int long\u0301 = 0;")
    assert_equal 2, long_uses("\u0663long a; \u0301long b;")
    # A letter of ASCII of either case and `_` start a name and go on with it
    assert_equal 0, long_uses('int Along = 0; int _long = 0; int long_min = 0;')
    # A universal character name starts a name too: no count sees it, the tokens do
    assert_equal ['\u00E9long', '\U000000E9long'], cpp_tokens('\u00E9long \U000000E9long')
    # GCC, Clang and MSVC take a $ in a name
    assert_equal 0, long_uses('int $long = 0; int long$ = 0;')
    # A blank that does not show and a byte order mark are not letters
    assert_equal 2, long_uses("long\u00A0a; \uFEFFlong b;")
    # The R at the end of a name does not start a raw literal
    assert_equal 1, long_uses("#define $R\nconst char * a = $R\"(\"; long x = 0; const char * b = \")\";\n")
    assert_equal 1, long_uses("#define \u00F1R\nconst char * a = \u00F1R\"(\"; long x = 0; const char * b = \")\";\n")
    # The same for the standard names
    assert_empty std_uses("\u00F1std::vector<int> v; std::vector\u00E9<int> w;")
    assert_equal({ 'vector' => 1 }, std_uses('std::vector<int> v;'))
  end
  
  def test_long_uses_leaves_a_line_out_only_for_the_marker_in_a_comment_with_a_reason
    assert_equal 0, long_uses("long n = strtol(s, nullptr, 10); // long-interop: what strtol gives\n")
    assert_equal 0, long_uses("long n = f(\"http://x\"); // of GMP (long-interop: what it gives)\n")
    assert_equal 0, long_uses('long n = strtol(s, nullptr, 10); // long-interop: without a line break')
    assert_equal 1, long_uses("long n; const char * s = \"long-interop:\";\n")
    assert_equal 1, long_uses("const char * marker = \"long-interop: why\"; long value;\n")
    assert_equal 1, long_uses("long n; // long-interop:\n")
    assert_equal 1, long_uses("long n; // long-interop: \t \n")
    assert_equal 1, long_uses('long n; // long-interop:')
    assert_equal 1, long_uses("long n; /* long-interop: why */\n")
    assert_equal 2, long_uses("long a; // long-interop:\nlong b; // the reason, a line below\n")
    assert_equal 1, long_uses("long a; // long-interop: why\nlong b;\n")
    # Only a comment of the code marks: not one that a literal or a block comment holds
    assert_equal 1, long_uses("long n; const char * s = \"// long-interop: why\";\n")
    assert_equal 1, long_uses("/* // long-interop: why */ long n;\n")
    assert_equal 1, long_uses("const char * s = R\"(\n// long-interop: why )\"; long n;\n")
    assert_equal 0, long_uses("/* a note */ long n; // long-interop: why\n")
    assert_equal 0, long_uses("const char * s = \"// a literal\"; long n; // long-interop: why\n")
    # and it marks its line alone, whatever the lines of what is before it
    assert_equal 1, long_uses("// long-interop: why\nlong n;\n")
    assert_equal 1, long_uses("long m;\n\nlong n; // long-interop: why\n")
    assert_equal 1, long_uses("long m; /* a comment\n   of two lines */ long n; // long-interop: why\n")
    assert_equal 1, long_uses("long m; f(R\"(\n)\"); long n; // long-interop: why\n")
    assert_equal 1, long_uses("long m; f(\"a\\\nb\"); long n; // long-interop: why\n")
    assert_equal 1, long_uses("long n; // long-interop: why\n\n/* a comment\n   of two lines */ f(R\"(\n)\"); long m;\n")
    # The reason has a letter or a digit, of any script: not only blanks that do not show, nor a sign
    assert_equal 1, long_uses("long n; // long-interop: \u00A0\n")
    assert_equal 1, long_uses("long n; // long-interop: \u200B\u2003\uFEFF\n")
    assert_equal 1, long_uses("long n; // long-interop: -\n")
    assert_equal 1, long_uses("long n; // the reason before it, long-interop:\n")
    assert_equal 0, long_uses("long n; // long-interop: \u00A0what GMP gives\n")
    assert_equal 0, long_uses("long n; // long-interop: \u03BB\n")
    assert_equal 0, long_uses("long n; // long-interop: 64\n")
  end
  
  def test_std_uses_leaves_a_line_out_only_for_the_marker_in_a_comment_with_a_reason
    one = { 'vector' => 1 }
    assert_empty std_uses("std::vector<int> v; // std-interop: what the other library takes\n")
    assert_empty std_uses('std::vector<int> v; // std-interop: without a line break')
    assert_equal one, std_uses("std::vector<int> v; const char * s = \"std-interop: why\";\n")
    assert_equal one, std_uses("std::vector<int> v; // std-interop:\n")
    assert_equal one, std_uses('std::vector<int> v; // std-interop:')
    assert_equal one, std_uses("std::vector<int> v; /* std-interop: why */\n")
    assert_equal one, std_uses("std::vector<int> v; // std-interop: why\nstd::vector<int> w;\n")
    # Only a comment of the code marks: not one that a literal or a block comment holds
    assert_equal one, std_uses("std::vector<int> v; const char * s = \"// std-interop: why\";\n")
    assert_equal one, std_uses("/* // std-interop: why */ std::vector<int> v;\n")
    assert_equal one, std_uses("const char * s = R\"(\n// std-interop: why )\"; std::vector<int> v;\n")
    assert_empty std_uses("/* a note */ std::vector<int> v; // std-interop: why\n")
    # and it marks its line alone, whatever the lines of what is before it
    assert_equal one, std_uses("// std-interop: why\nstd::vector<int> v;\n")
    assert_equal one, std_uses("std::vector<int> w;\n\nstd::vector<int> v; // std-interop: why\n")
    assert_equal one, std_uses("std::vector<int> w; /* a comment\n   of two lines */ std::vector<int> v; // std-interop: why\n")
    assert_equal one, std_uses("std::vector<int> w; f(R\"(\n)\"); std::vector<int> v; // std-interop: why\n")
    # The line of a use is that of its std
    assert_equal one, std_uses("std::\n  vector<int> v; // std-interop: why\n")
    assert_empty std_uses("std:: // std-interop: why\n  vector<int> v;\n")
    assert_equal({ 'list' => 1 }, std_uses("std::vector<int> v; std::list<int> // std-interop: why\n  l; std::list<int> m;\n"))
    # The reason has a letter or a digit
    assert_equal one, std_uses("std::vector<int> v; // std-interop: \u00A0\n")
    assert_equal one, std_uses("std::vector<int> v; // std-interop: -\n")
    assert_empty std_uses("std::vector<int> v; // std-interop: \u03BB\n")
  end
  
  def test_added_long_uses_counts_what_a_file_adds
    path = 'tpl_x.H'
    before = 'origin/main'
    old_content = "long a;\nlong long w;\nlong b;\n"
    cases = {
      old_content => 0,
      "long b;\nlong a;\nlong long w;\n" => 0, # moved
      "long a;\nlong long w;\n" => 0, # one less
      "long a;\nlong long w;\nstd::ptrdiff_t b;\nlong c;\n" => 0, # one for another
      "#{old_content}long c;\n" => 1,
      "#{old_content}long c;\nunsigned long d;\n" => 2,
      "#{old_content}long long c;\nlong double d;\n" => 0,
      "#{old_content}long c = strtol(s, nullptr, 10); // long-interop: what strtol gives\n" => 0
    }
    def_mock_git_show({ "#{before}:#{path}" => old_content }) do
      cases.each do |new_content, added|
        def_mock_file_read({ path => new_content }) do
          assert_equal added, added_long_uses(before, path), new_content
        end
      end
    end
  end

  def test_added_long_uses_of_a_new_and_of_a_renamed_file
    before = 'origin/main'
    code = "long a;\nunsigned long b;\n"
    def_mock_git_show({ "#{before}:old.H" => code }) do
      def_mock_file_read({ 'new.H' => code, 'fresh.H' => code }) do
        assert_equal 0, added_long_uses(before, 'new.H', 'old.H')
        assert_equal 2, added_long_uses(before, 'fresh.H')
      end
    end
  end

  def test_long_checked_library_files
    assert long_checked_library_file?('tpl_dynArray.H')
    assert long_checked_library_file?('ah-convert.H')
    assert long_checked_library_file?('hash-fct.C')
    refute long_checked_library_file?('gmpfrxx.h')
    refute long_checked_library_file?('Tests/dynarray.cc')
    refute long_checked_library_file?('Tests/graph_harness.H')
    refute long_checked_library_file?('Examples/dijkstra_example.cc')
    refute long_checked_library_file?('scripts/ci_policy_checks.rb')
    refute long_checked_library_file?('CMakeLists.txt')
  end

  # One failure for each file of the library that names long more times
  # than before: not for the files of GMP, the tests, a file that is gone,
  # one that names it fewer times, nor one renamed with what it had
  def test_long_failures_names_each_file_of_the_library_that_adds_a_long
    before = 'origin/main'
    olds = { 'tpl_x.H' => "long a;\n", 'tpl_y.H' => "long a;\nlong b;\n", 'tpl_old.H' => "long a;\n" }
    news = { 'tpl_x.H' => "long a;\nlong b;\nunsigned long c;\n", 'tpl_y.H' => "long long a;\nlong b;\n",
             'gmpfrxx.h' => "long a;\n", 'Tests/x_test.cc' => "long a;\n", 'tpl_new.H' => "unsigned long n;\n",
             'tpl_renamed.H' => "long a;\n", 'tpl_marked.H' => "long a; // long-interop: what GSL takes\n" }
    details = (news.keys + ['tpl_gone.H']).map { |p| { status: 'M', path: p, old_path: p } }
    details.find { |d| d[:path] == 'tpl_renamed.H' }.merge!(status: 'R', old_path: 'tpl_old.H')
    Dir.mktmpdir do |dir|
      Dir.chdir(dir) do
        FileUtils.mkdir_p('Tests')
        news.each { |path, text| File.write(path, text) }
        def_mock_git_show(olds.transform_keys { |path| "#{before}:#{path}" }) do
          failures = long_failures(before, details)
          assert_equal 2, failures.size, failures.inspect
          assert_match(/\Atpl_x\.H names the type long 2 more times than before: /, failures[0])
          assert_match(/\Atpl_new\.H names the type long 1 more time than before: /, failures[1])
          failures.each { |f| assert_includes f, '`// long-interop: <why>`' }
        end
      end
    end
  end

  # The macros that the check knows are those that ah-errors.H defines to
  # throw: a new one would be missed
  def test_error_macros_are_those_of_ah_errors
    defined = File.read(File.join(__dir__, '..', 'ah-errors.H'))
                  .scan(/^\s*#\s*define\s+(ah_\w+)\(/).flatten
                  .map { |name| name.sub(/_(?:if|unless)(?:_constexpr)?\z/, '') }.uniq
    assert_equal ERROR_MACROS.sort, (defined - ['ah_warning']).sort
  end

  def test_misplaced_error_conditions_finds_each_form
    cases = {
      'if (c) ah_domain_error() << "x";' => [1],
      'if (c) { ah_domain_error() << "x"; }' => [1],
      'if (c) [[unlikely]] ah_domain_error() << "x";' => [1],
      'if (c) [[unlikely]] { ah_domain_error() << "x"; }' => [1],
      'else if (c) ah_range_error() << "x";' => [1],
      'if constexpr (c) ah_runtime_error() << "x";' => [1],
      'if (f(a, (b)) and g[0]) ah_length_error() << "x";' => [1],
      "if (auto r = w.lock();\n    r != nullptr and r->on())\n  ah_logic_error_if(true)\n    << \"x\";" => [3],
      'if (c) { ah_out_of_range_error_if(true) << ""; }' => [1],
      "default:\n  ah_invalid_argument_if(true) << \"x\";" => [2],
      'ah_overflow_error_unless(false) << "x";' => [1],
      'ah_underflow_error_if(1) << "x"; ah_bad_alloc_if(0) << "x";' => [1, 1],
      'ah_fatal_error_if_constexpr(true) << "x";' => [1],
      "if (a)\n  ah_domain_error() << 1;\nif (b)\n  ah_domain_error() << 2;" => [2, 4]
    }
    cases.each { |code, lines| assert_equal lines, misplaced_error_conditions(code), code }
  end

  def test_misplaced_error_conditions_leaves_the_throws_that_have_no_condition_to_take
    [
      'ah_domain_error_if(c) << "x";',
      'ah_domain_error_unless(c) << "x"; ah_runtime_error_if_constexpr(not T) << "x";',
      'ah_domain_error_if(true_value) << "x"; ah_domain_error_if(true and c) << "x";',
      "switch (s) { case 1: break; default: ah_invalid_argument() << \"x\"; }",
      "if (c) f(); else ah_domain_error() << \"x\";",
      "if (c) { failed = true; ah_domain_error() << \"x\"; }",
      "if (c) return 0;\nah_domain_error() << \"x\";",
      "if (c) { f(); }\nah_domain_error() << \"x\";",
      "while (c) ah_domain_error() << \"x\";",
      "#if (ALEPH_X)\nah_domain_error() << \"x\";\n#endif",
      "[[noreturn]] void fail() { ah_domain_error() << \"x\"; }",
      "// if (c) ah_domain_error_if(true) << \"x\";\nconst char * s = \"if (c) ah_domain_error() << x\";",
      "/* if (c) { ah_range_error_if(true); } */"
    ].each { |code| assert_empty misplaced_error_conditions(code), code }
  end

  def test_throw_checked_library_files
    assert throw_checked_library_file?('tpl_olhash.H')
    assert throw_checked_library_file?('hash-fct.C')
    refute throw_checked_library_file?('ah-errors.H')
    refute throw_checked_library_file?('Tests/olhash.cc')
    refute throw_checked_library_file?('Examples/huffman_example.cc')
    refute throw_checked_library_file?('scripts/ci_policy_checks.rb')
  end

  # One failure for each file of the library that throws more errors with
  # their condition out of the macro than before: not for ah-errors.H, the
  # tests, a file that is gone, one that has fewer, nor one renamed or
  # moved with what it had
  def test_throw_failures_names_each_file_of_the_library_that_adds_one
    before = 'origin/main'
    bad = "if (c) ah_domain_error() << \"x\";\n"
    good = "ah_domain_error_if(c) << \"x\";\n"
    olds = { 'tpl_x.H' => bad, 'tpl_y.H' => bad * 2, 'tpl_moved.H' => "int a;\n#{bad}", 'tpl_old.H' => bad }
    news = { 'tpl_x.H' => "#{bad}int b;\nif (d) { ah_range_error_if(true) << 1; }\n", 'tpl_y.H' => good + bad,
             'tpl_moved.H' => "#{bad}int a;\n", 'ah-errors.H' => bad, 'Tests/x_test.cc' => bad,
             'tpl_new.H' => bad, 'tpl_renamed.H' => bad }
    details = (news.keys + ['tpl_gone.H']).map { |p| { status: 'M', path: p, old_path: p } }
    details.find { |d| d[:path] == 'tpl_renamed.H' }.merge!(status: 'R', old_path: 'tpl_old.H')
    Dir.mktmpdir do |dir|
      Dir.chdir(dir) do
        FileUtils.mkdir_p('Tests')
        news.each { |path, text| File.write(path, text) }
        def_mock_git_show(olds.transform_keys { |path| "#{before}:#{path}" }) do
          failures = throw_failures(before, details)
          assert_equal 2, failures.size, failures.inspect
          assert_match(/\Atpl_x\.H throws 1 more error than before with the condition out of the macro \(lines 1, 3\): /,
                       failures[0])
          assert_match(/\Atpl_new\.H throws 1 more error than before with the condition out of the macro \(line 1\): /, failures[1])
          failures.each { |f| assert_includes f, '`ah_domain_error_if(c) << "f(): " << value`' }
        end
      end
    end
  end

  def test_cplusplus_comparisons_finds_each_form
    cases = {
      '#if __cplusplus >= 202002L' => [1],
      '#if __cplusplus > 201703L' => [1],
      '#if __cplusplus < 202002L' => [1],
      '#if __cplusplus <= 201703L' => [1],
      '#if __cplusplus == 202002L' => [1],
      '#if __cplusplus != 199711L' => [1],
      '#if 202002L <= __cplusplus' => [1],
      '#if 201703L < __cplusplus' => [1],
      '#if 202002L >= __cplusplus' => [1],
      '#if 202302L > __cplusplus' => [1],
      '#if 202002L == __cplusplus' => [1],
      '#if 199711L != __cplusplus' => [1],
      'static_assert(__cplusplus>=202002L);' => [1],
      "#if X && \\\n    __cplusplus >= 202002L && \\\n    Y" => [2],
      "#if __cplusplus >= 202302L\n#elif __cplusplus > 201703L\n#endif" => [1, 2],
      '#if (__cplusplus) >= 202002L' => [1],
      '#if 202002L <= (__cplusplus)' => [1],
      '#if ((__cplusplus)) != 199711L' => [1],
      '#if 201703L < ( ( __cplusplus ) )' => [1],
      '#if (__cplusplus >= 202002L)' => [1],
      '#if 202002L == (__cplusplus' => [1],
      '__cplusplus' => [],
      '#if __cplusplus' => []
    }
    cases.each { |code, lines| assert_equal lines, cplusplus_comparisons(code), code }
  end

  def test_cplusplus_comparisons_leaves_what_does_not_compare_it
    [
      "#ifdef __cplusplus\nextern \"C\" {\n#endif",
      '#ifndef __cplusplus',
      '#if defined(__cplusplus) && X',
      '#if defined __cplusplus',
      '#if defined ( __cplusplus ) || X',
      'f((__cplusplus));',
      'constexpr long standard = __cplusplus;',
      '#if defined(_MSVC_LANG) && _MSVC_LANG >= 202002L',
      '#if __cpp_lib_ranges >= 202106L && __cpp_impl_coroutine >= 201902L',
      '// #if __cplusplus >= 202002L',
      '/* #if __cplusplus >= 202002L */',
      'const char * s = "__cplusplus >= 202002L";',
      "__cplusplus\n#include <vector>",       # no token before the first
      "= __cplusplus;\n#include <vector>",  # nor two before the second
      "((__cplusplus\n#include <vector>",   # nor any before the parentheses
      "= (__cplusplus);\n#include <vector>" # nor two before them
    ].each { |code| assert_empty cplusplus_comparisons(code), code }
  end

  # One failure for each file of C++ that compares __cplusplus, in any
  # folder: not for a file that does not, one that is gone, one of
  # third_party, nor one that is not C++
  def test_cplusplus_failures_names_each_file_of_cpp_that_compares_it
    bad = "#if __cplusplus >= 202002L\n#endif\n"
    files = { 'tpl_x.H' => "int a;\n#{bad}#if __cplusplus < 202002L\n#endif\n", 'Tests/x_test.cc' => bad,
              'Examples/y.cc' => "int b;\n#{bad}", 'hash-fct.C' => bad,
              'tpl_good.H' => "#if defined(__cpp_lib_ranges)\n#endif\n", 'third_party/v.h' => bad,
              'notes.md' => bad, 'scripts/x.rb' => bad }
    details = (files.keys + ['tpl_gone.H']).map { |path| { status: 'M', path: path, old_path: path } }
    Dir.mktmpdir do |dir|
      Dir.chdir(dir) do
        FileUtils.mkdir_p(%w[Tests Examples third_party scripts])
        files.each { |path, text| File.write(path, text) }
        failures = cplusplus_failures(details)
        assert_equal 4, failures.size, failures.inspect
        assert_match(/\Atpl_x\.H compares __cplusplus \(lines 2, 4\), which MSVC keeps at 199711L /, failures[0])
        assert_match(%r{\ATests/x_test\.cc compares __cplusplus \(line 1\), }, failures[1])
        assert_match(%r{\AExamples/y\.cc compares __cplusplus \(line 2\), }, failures[2])
        assert_match(/\Ahash-fct\.C compares __cplusplus \(line 1\), /, failures[3])
        failures.each { |f| assert_includes f, '`__cpp_impl_coroutine >= 201902L`' }
      end
    end
  end

  # The check looks only at the files that a change touches: this keeps
  # the rest of the repository without any
  def test_no_file_of_cpp_of_the_repository_compares_cplusplus
    root = File.expand_path('..', __dir__)
    paths = Dir.chdir(root) { `git ls-files -z`.split("\0") }
    skip 'not in a git checkout' if paths.empty?

    found = paths.filter_map do |path|
      next unless CPLUSPLUS_CHECKED_EXTS.include?(File.extname(path)) && !vendored_path?(path)

      full = File.join(root, path)
      next unless File.file?(full)

      lines = cplusplus_comparisons(File.read(full, encoding: 'UTF-8'))
      "#{path}: #{lines.join(', ')}" unless lines.empty?
    end
    assert_empty found
  end

  private

  # A test with two std::vector, a and b, apart from the assertion that a
  # pull request changes, so that the changes merge
  X_TEST = "#include <vector>\nstd::vector<int> a;\nint f() { return 1; }\n" \
           "int g() { return 3; }\nint h() { return 4; }\nint k() { return 5; }\n" \
           "std::vector<int> b;\n"

  # Yields, in a repository of its own whose origin is a bare repository,
  # the commits by name: b0 has X_TEST in Tests/x_test.cc; assertion, from
  # b0, changes its assertion; addition, from b0, adds a third std::vector;
  # and b1, from b0 and the master of origin, drops b
  def in_a_repository_whose_master_moved
    Dir.mktmpdir do |dir|
      run!(['git', 'init', '-q', '--bare', '-b', 'master', "#{dir}/origin.git"])
      run!(['git', 'clone', '-q', "#{dir}/origin.git", "#{dir}/work"])
      Dir.chdir("#{dir}/work") do
        git = ->(*args) { run!(['git', '-c', 'user.name=t', '-c', 'user.email=t@t', *args]).strip }
        commit = lambda do |from, text, message|
          git.call('switch', '-q', '--detach', from) if from
          FileUtils.mkdir_p('Tests')
          File.write('Tests/x_test.cc', text)
          git.call('add', '-A')
          git.call('commit', '-q', '-m', message)
          git.call('rev-parse', 'HEAD')
        end
        c = { b0: commit.call(nil, X_TEST, 'b0') }
        c[:assertion] = commit.call(c[:b0], X_TEST.sub('return 1', 'return 2'), 'assertion')
        c[:addition] = commit.call(c[:b0], "#{X_TEST}std::vector<int> c;\n", 'addition')
        c[:b1] = commit.call(c[:b0], X_TEST.sub("std::vector<int> b;\n", ''), 'b1')
        git.call('push', '-q', 'origin', "#{c[:b1]}:refs/heads/master")
        yield git, c
      end
    end
  end

  def def_mock_run(results)
    call_count = 0
    old_method = method(:run!)
    Object.send(:define_method, :run!) do |*_args|
      results[call_count].tap { call_count += 1 }
    end
    yield
  ensure
    Object.send(:define_method, :run!, old_method)
  end

  def def_mock_git_show(mapping)
    old_method = method(:git_show_optional)
    Object.send(:define_method, :git_show_optional) do |spec|
      mapping[spec]
    end
    yield
  ensure
    Object.send(:define_method, :git_show_optional, old_method)
  end

  def def_mock_file_read(mapping)
    old_method = File.method(:read)
    File.singleton_class.send(:define_method, :read) do |p|
      mapping.key?(p) ? mapping[p] : old_method.call(p)
    end
    yield
  ensure
    File.singleton_class.send(:define_method, :read, old_method)
  end
end


# The check of the moved-from pattern (scripts/ci_moved_from_check.rb)
class TestMovedFromCheck < Minitest::Test
  STORAGE = <<~CPP
    class Storage
    {
      Array<int> items;
      size_t n = 0;
    public:
      size_t size() const { return n; }
    };
  CPP

  # The same class, in the namespace F and in the class template Sync
  F_STORAGE = "namespace F\n{\n#{STORAGE}}\n".freeze
  SYNC_STORAGE = "template <class T>\nstruct Sync\n{\n#{STORAGE}};\n".freeze

  def problems(src, tests = '', headers = '')
    moved_from_problems(src, tests, headers + src).map { |_, msg| msg[/\A\w+/] }
  end

  def test_flags_a_class_whose_implicit_move_copies_a_size
    assert_equal ['Storage'], problems(STORAGE)
  end

  def test_a_marked_class_passes
    assert_empty problems(STORAGE.sub("{\n", "{\n  // moved-from: n is a parameter\n"))
  end

  def test_a_tested_class_passes
    assert_empty problems(STORAGE, 'template <> struct Moved_From_Case<Storage> {};')
  end

  def test_an_alias_names_the_class_in_a_test
    assert_empty problems(STORAGE, 'Moved_From_Case<Int_Storage>', 'using Int_Storage = Storage;')
  end

  def test_an_alias_of_a_test_names_the_class_in_it
    assert_empty problems(STORAGE, "using Int_Storage = Storage;\nMoved_From_Case<Int_Storage>")
  end

  # The name of the class elsewhere in a test, as a use, a comment or a
  # case of another class, does not test it
  def test_only_a_moved_from_case_tests_a_class
    tests = "// Storage\nStorage s;\ntemplate <> struct Moved_From_Case<Other_Storage> {};\n"
    assert_equal ['Storage'], problems(STORAGE, tests)
    assert_empty problems(F_STORAGE, tests + "template <> struct Moved_From_Case<F::Storage> {};\n")
  end

  # A name qualified with another scope names another class: the Storage
  # of Other does not test the global one, nor that of F (c03)
  def test_a_qualified_name_names_the_class_of_its_scope
    assert_equal ['Storage'], problems(STORAGE, 'Moved_From_Case<Other::Storage>')
    assert_equal ['Storage'], problems(F_STORAGE, 'Moved_From_Case<Other::Storage>')
    assert_empty problems(F_STORAGE, 'Moved_From_Case<F::Storage>')
    assert_empty problems(F_STORAGE, 'Moved_From_Case<Storage>')
    assert_empty problems(STORAGE, 'Moved_From_Case<::Storage>')
    nested = "class Fft\n{\n  Array<int> a;\npublic:\n  Fft(Fft &&) = delete;\n#{STORAGE}};\n"
    assert_empty problems(nested, "using F = Fft;\nMoved_From_Case<F::Storage>")
    assert_empty problems(nested, 'Moved_From_Case<F::Storage>', 'using F = Aleph::Fft;')
    assert_equal ['Storage'], problems(nested, "using F = Other;\nMoved_From_Case<F::Storage>")
    assert_equal ['Storage'], problems(STORAGE, "using F = Other;\nusing W = F::Storage;\nMoved_From_Case<W>")
  end

  # A pointer, a reference or an array of a class is not the class (c02)
  def test_a_pointer_to_the_class_does_not_name_it
    assert_equal ['Storage'], problems(STORAGE, "using P = Storage *;\nMoved_From_Case<P>")
    assert_equal ['Storage'], problems(STORAGE, "using R = const Storage &;\nMoved_From_Case<R>")
    assert_equal ['Storage'], problems(STORAGE, "using A = Storage[4];\nMoved_From_Case<A>")
    assert_equal ['Storage'], problems(STORAGE, 'Moved_From_Case<Storage *>')
    assert_empty problems(STORAGE, "using P = Storage;\nMoved_From_Case<P>")
    assert_empty problems(STORAGE, "using C = const Storage;\nMoved_From_Case<C>")
  end

  # A case of a type that takes the class as an argument tests that type,
  # not the class: the moves of Array<Storage> do not run those of Storage.
  # Nor is an alias of, or a class derived from, such a type one of it
  def test_a_case_of_a_type_that_takes_the_class_does_not_test_it
    assert_equal ['Storage'], problems(STORAGE, 'template <> struct Moved_From_Case<Array<Storage>> {};')
    assert_equal ['Storage'], problems(STORAGE, "using Wrapped = Array<Storage>;\nMoved_From_Case<Wrapped>")
    assert_equal ['Storage'], problems(STORAGE, 'Moved_From_Case<Wrapped>', 'using Wrapped = Array<Storage>;')
    assert_equal ['Storage'], problems(STORAGE, "struct D : Array<Storage> {};\nMoved_From_Case<D>")
    assert_empty problems(F_STORAGE, "using Wrapped = F::Storage;\nMoved_From_Case<Wrapped>")
    assert_empty problems(SYNC_STORAGE, "using Ptr = Sync<long>::Storage;\nMoved_From_Case<Ptr>")
    assert_empty problems(F_STORAGE, "struct D : public F::Storage {};\nMoved_From_Case<D>")
  end

  # An alias or a class in a comment or a literal names nothing, and a
  # qualified name is not a base clause
  def test_aliases_and_bases_only_in_code_name_the_class
    assert_equal ['Storage'],
                 problems(STORAGE, "using Alias = Other;\n// using Alias = Storage;\nMoved_From_Case<Alias>")
    assert_equal ['Storage'], problems(STORAGE, 'Moved_From_Case<Alias>', '/* using Alias = Storage; */')
    assert_equal ['Storage'],
                 problems(STORAGE, "const char * s = \"using Alias = Storage;\";\nMoved_From_Case<Alias>")
    assert_equal ['Storage'], problems(STORAGE, "// struct D : Storage {};\nMoved_From_Case<D>")
    assert_equal ['Storage'], problems(STORAGE, 'Moved_From_Case<N>', 'friend class N::Helper<Storage>;')
  end

  # The access labels of a nested class are not those of the class
  def test_a_nested_class_with_access_labels
    src = STORAGE.sub("{\n", "{\n  struct Node { public: int x; };\n")
    assert_equal ['Storage'], problems(src)
  end

  # A brace initializer does not make a member a function
  def test_a_member_with_a_brace_initializer
    src = STORAGE.sub('size_t n = 0;', 'size_t n{count()};')
    assert_equal ['Storage'], problems(src)
  end

  def test_a_defaulted_move_is_implicit
    assert_equal ['Storage'], problems(STORAGE.sub('public:', "public:\n  Storage(Storage &&) = default;"))
  end

  def test_a_destructor_makes_the_moves_copies
    assert_empty problems(STORAGE.sub('public:', "public:\n  ~Storage() { }"))
  end

  def test_written_moves_need_a_test
    src = STORAGE.sub('public:', "public:\n  Storage(Storage && o) noexcept\n" \
                                 "    : items(std::move(o.items)), n(std::exchange(o.n, 0)) { }")
    assert_equal ['Storage'], problems(src)
    assert_empty problems(src, 'Moved_From_Case<Storage>')
  end

  def test_an_aggregate_is_not_flagged
    src = "struct Result\n{\n  Array<int> path;\n  size_t cost = 0;\n  bool ok() const { return true; }\n};\n"
    assert_empty problems(src)
  end

  def test_comments_literals_and_other_branches_do_not_count
    src = <<~CPP
      // class Fake { Array<int> a; size_t n; public: void f(); };
      const char * s = "class Fake2 { Array<int> a; size_t n; public: void f(); };";
      const char * r = R"x(class Fake3 { Array<int> a; size_t n; public: void f(); };)x";
      int big = 1'000'000;
      #if X
      class Real { Array<int> a; size_t n; public: void f(); };
      #else
      class Other { Array<int> a; size_t n; public: void f(); };
      #endif
    CPP
    assert_equal ['Real'], problems(src)
  end

  def test_enumerations_and_aliases_are_scalars
    src = "enum class Mode { a, b };\nusing Count = std::size_t;\n" \
          "class E { Array<int> a; Mode m; public: void f(); };\n" \
          "class F { Array<int> a; Count c; public: void f(); };\n"
    assert_equal %w[E F], problems(src)
  end

  def test_a_nested_class_under_a_base_clause
    src = "template <class T> class Outer : public Base<T>\n{\n" \
          "  class Inner { DynList<T> l; T * last; public: void f(); };\n" \
          "  Inner in;\npublic:\n  void g();\n};\n"
    assert_equal ['Inner'], problems(src)
  end

  def test_a_class_that_the_base_had_does_not_fail
    Dir.mktmpdir do |dir|
      Dir.chdir(dir) do
        File.write('storage.H', STORAGE)
        old = Open3.method(:capture2)
        detail = [{ path: 'storage.H', old_path: 'storage.H' }]
        begin
          Open3.singleton_class.send(:define_method, :capture2) { |*_a, **_k| [STORAGE, nil] }
          assert_empty moved_from_failures('origin/master', detail)
          Open3.singleton_class.send(:define_method, :capture2) { |*_a, **_k| ['', nil] }
          assert_equal 1, moved_from_failures('origin/master', detail).size
        ensure
          Open3.singleton_class.send(:define_method, :capture2, old)
        end
      end
    end
  end
end
