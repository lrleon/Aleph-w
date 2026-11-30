#!/usr/bin/env ruby

require 'minitest/autorun'
require 'set'
require 'tmpdir'
require_relative 'ci_header_doc_coverage'
require_relative 'fixtures/header_doc_cases'

class TestCiHeaderDocCoverage < Minitest::Test
  MATRIX_CATEGORIES = ['layout x documentation x context', 'touches the signature',
                       'does not touch the signature', 'kind of declaration', 'not a declaration',
                       'found in real code'].freeze

  # The failed cases of the matrix, with one run of Doxygen for all of them
  def self.matrix_failures
    @matrix_failures ||= Dir.mktmpdir do |dir|
      cases = HeaderDocCases.all
      by_text = {}
      paths = cases.map do |c|
        by_text[c.text] ||= File.join(dir, "case#{by_text.size}.H").tap { |p| File.write(p, c.text) }
      end
      doxygen = DoxygenDeclarations.read(by_text.values)
      cases.each_with_index.filter_map do |c, i|
        added = c.added == :all ? (1..c.text.lines.size).to_set : c.added.to_set
        documented, undocumented = parse_changed_public_declarations(
          paths[i], added, doxygen.fetch(DoxygenDeclarations.key(paths[i]), [])
        )
        got = counted(documented, true) + counted(undocumented, false)
        next if got.sort_by(&:to_s) == c.expected.sort_by(&:to_s)

        "#{c.category}\n  expected #{c.expected.sort_by(&:to_s)}\n  got      #{got.sort_by(&:to_s)}"
      end
    end
  end

  # [group, name, documented?] of each declaration but the wrapper classes
  def self.counted(declarations, documented)
    declarations.reject { |d| d.name.start_with?('W_') }.map do |d|
      [CppDeclarations::TYPE_KINDS.include?(d.kind) ? :type : :fn, d.name.delete(' '), documented]
    end
  end

  MATRIX_CATEGORIES.each do |category|
    define_method("test_matrix_#{category.tr(' ', '_')}") do
      assert HeaderDocCases.all.any? { |c| c.category.start_with?("#{category}:") }, 'no case'
      failed = self.class.matrix_failures.select { |f| f.start_with?("#{category}:") }
      assert failed.empty?, "#{failed.size} cases fail:\n#{failed.first(5).join("\n")}"
    end
  end

  def test_every_case_of_the_matrix_is_in_a_tested_category
    others = HeaderDocCases.all.reject do |c|
      MATRIX_CATEGORIES.any? { |category| c.category.start_with?("#{category}:") }
    end
    assert_empty others.map(&:category)
  end

  def test_a_header_that_doxygen_does_not_report_fails
    Dir.mktmpdir do |dir|
      header = File.join(dir, 'x.H')
      File.write(header, "int f();\n")
      error = assert_raises(RuntimeError) { DoxygenDeclarations.read([header], 'GENERATE_XML' => 'NO') }
      assert_match(/did not report 1 headers/, error.message)
    end
  end

  def test_a_report_that_misses_one_of_the_headers_fails
    Dir.mktmpdir do |dir|
      reported, missed = %w[a.H b.H].map do |name|
        File.join(dir, name).tap { |path| File.write(path, "int #{name[0]}();\n") }
      end
      error = assert_raises(RuntimeError) { DoxygenDeclarations.read([reported, missed], 'EXCLUDE' => missed) }

      assert_equal "doxygen did not report 1 headers, as #{File.realpath(missed)}", error.message
    end
  end

  def test_a_missing_doxygen_is_not_silently_ignored
    path = ENV.fetch('PATH')
    Dir.mktmpdir do |dir|
      header = File.join(dir, 'x.H')
      File.write(header, "int f();\n")
      ENV['PATH'] = dir
      assert_raises(SystemCallError) { DoxygenDeclarations.read([header]) }
    end
  ensure
    ENV['PATH'] = path
  end

  # Whatever the order of Doxygen, overloads on one line go by column
  def test_overloads_on_one_line_are_paired_by_column
    entry = lambda do |column, documented|
      DoxygenDeclarations::Entry.new(type: false, name: 'f', line: 1, column: column, documented: documented)
    end
    Dir.mktmpdir do |dir|
      path = File.join(dir, 'x.H')
      File.write(path, "void f(int); void f(double\n  x);\n")
      # only line 2 is touched: the second overload, at the larger column
      documented, undocumented = parse_changed_public_declarations(path, Set[2],
                                                                   [entry.(19, false), entry.(6, true)])

      assert_empty documented
      assert_equal ['f'], undocumented.map(&:name)
    end
  end

  # A header with a character that is not ASCII took time that grew with the
  # square of its size, 26 s for the longest of the library. Both are measured
  # in CPU time, so a busy machine slows them alike
  def test_the_tokenizer_takes_as_long_with_non_ascii_text
    cost = lambda do |comment|
      source = "int f(int x); // #{comment}\n" * 6_000
      GC.start
      start = Process.clock_gettime(Process::CLOCK_PROCESS_CPUTIME_ID)
      CppDeclarations.tokens(source)
      Process.clock_gettime(Process::CLOCK_PROCESS_CPUTIME_ID) - start
    end
    plain = cost.('n')

    assert_operator cost.('ñ'), :<, (4 * plain) + 0.2
  end

  # Doxygen reports a "= delete" overload, which is not counted: the one after
  # it on its line pairs with the second entry
  def test_a_deleted_overload_keeps_its_entry
    entry = lambda do |column, documented|
      DoxygenDeclarations::Entry.new(type: false, name: 'f', line: 1, column: column, documented: documented)
    end
    Dir.mktmpdir do |dir|
      path = File.join(dir, 'x.H')
      File.write(path, "void f(int) = delete; void f(double);\n")
      documented, undocumented = parse_changed_public_declarations(path, Set[1],
                                                                   [entry.(6, true), entry.(28, false)])

      assert_empty documented
      assert_equal ['f'], undocumented.map(&:name)
    end
  end

  def test_a_header_whose_diff_cannot_be_read_is_named
    arguments = ARGV.dup
    ARGV.replace(['--diff-range', 'base...head'])
    define_singleton_method(:changed_in_scope_headers) { |_| ['broken.H'] }
    define_singleton_method(:added_lines_for_file) { |_, _| raise 'git diff failed' }
    status = nil
    out, = capture_io { status = main }

    assert_equal 1, status
    assert_includes out, '[fail] unable to analyze broken.H: git diff failed'
  ensure
    ARGV.replace(arguments)
  end

  def test_nested_template_class_documentation_is_checked
    documented, undocumented = parse_header(<<~CPP)
      /** @brief A documented class. */
      template <typename T = Box<Box<int>>> class C
      {
      };
      template <typename T = Box<Box<int>>> struct D
      {
      };
      /** @brief A documented specialization. */
      template <> struct hash<C<int>>
      {
      };
    CPP

    assert_equal %w[C hash], documented.map(&:name)
    assert_equal ['D'], undocumented.map(&:name)
  end

  def test_extern_c_declarations_are_checked_without_counting_function_bodies
    documented, undocumented = parse_header(<<~CPP)
      extern "C" {
        /** @brief A documented API. */
        int api();
        int missing();
        /** @brief A documented wrapper. */
        inline int wrapper() {
          std::abort();
          return 0;
        }
      }
    CPP

    assert_equal %w[api wrapper], documented.map(&:name)
    assert_equal ['missing'], undocumented.map(&:name)
  end

  private

  def parse_header(content)
    Dir.mktmpdir do |dir|
      path = File.join(dir, 'coverage.H')
      File.write(path, content)
      parse_changed_public_declarations(path, Set.new(1..content.lines.size))
    end
  end
end
