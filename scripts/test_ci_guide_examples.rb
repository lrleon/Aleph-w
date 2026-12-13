#!/usr/bin/env ruby
# frozen_string_literal: true

require 'fileutils'
require 'minitest/autorun'
require 'open3'
require 'tmpdir'
require_relative 'ci_guide_examples'

# Tests of the gate of the examples of the guides: of its parts, on texts,
# and of the whole of it, on small trees that the compiler of the machine
# compiles, links and runs
class TestCiGuideExamples < Minitest::Test
  SCRIPT = File.join(__dir__, 'ci_guide_examples.rb')
  CXX = ENV.fetch('CXX', 'g++')

  # The header of a library with a class and a function in Aleph, a class of
  # a namespace of it, and one out of it, as tpl_splay_tree.H has
  THING = <<~CPP
    #ifndef THING_H
    #define THING_H
    namespace Aleph
    {
      template <typename T> struct Thing { T value = 0; T get() const { return value; } };
      int twice(int x);
      namespace CA { struct Lattice {}; }
    }
    struct Outside {};
    #endif
  CPP
  LIBRARY = "#include <Thing.H>\nint Aleph::twice(int x) { return 2 * x; }\n"
  PROGRAM = "#include <Thing.H>\n\nint main() { return Aleph::twice(1) == 2 ? 0 : 1; }\n"
  FRAGMENT = "#include <Thing.H>\n\nAleph::Thing<int> thing;\nint four = Aleph::twice(2);\n"
  ROW = "| `Thing.H` | `Thing<T>`, `twice()`, `CA::Lattice`, `Outside`, `Thing::get()`, ... | A thing |\n"

  def block(code, kind = 'cpp')
    "```#{kind}\n#{code}```\n"
  end

  # A header whose comment has an example
  def header_with(code)
    "#include <Thing.H>\n/** @file\n *  @code\n *  #{code} *  @endcode\n */\n"
  end

  # A tree with what the gate reads: `files` go over the guides and the
  # headers that pass
  def tree(files = {})
    defaults = { 'README.md' => "# Guide\n\n#{block(PROGRAM)}\n#{ROW}", 'README.es.md' => block(PROGRAM),
                 'Thing.H' => THING, 'net_apps.H' => "/* Nothing */\n", 'tpl_netcapgraph.H' => "/* Nothing */\n",
                 'Examples/thing_example.cc' => "int main() {}\n" }
    Dir.mktmpdir do |root|
      defaults.merge(files).each do |path, text|
        FileUtils.mkdir_p(File.dirname(File.join(root, path)))
        File.write(File.join(root, path), text)
      end
      yield root
    end
  end

  # The gate on a tree: its exit status and what it prints
  def gate(files, *args, env: {})
    tree(files) do |root|
      out, status = Open3.capture2e(env, 'ruby', SCRIPT, '--root', root, '--cxx', CXX, '--jobs', '2', *args)
      return [status.exitstatus, out]
    end
  end

  # The library of THING, built for the block
  def with_library
    Dir.mktmpdir do |dir|
      File.write(File.join(dir, 'Thing.H'), THING)
      File.write(File.join(dir, 'library.cc'), LIBRARY)
      assert system(CXX, '-std=c++20', "-I#{dir}", '-c', "#{dir}/library.cc", '-o', "#{dir}/library.o")
      assert system('ar', 'rcs', "#{dir}/library.a", "#{dir}/library.o")
      yield "#{dir}/library.a"
    end
  end

  # The gate that also runs the examples, with the library of THING
  def run_gate(files, *args)
    with_library { |library| gate(files, '--run', '--library', library, *args) }
  end

  def places(examples)
    examples.map { |e| [e.line, e.code] }
  end

  def test_it_takes_the_cpp_blocks_of_a_guide_and_the_line_where_each_begins
    text = "# Title\n#{block("ls\n", 'bash')}#{block("int a;\nint b;\n")}text\n#{block("no\n", 'text')}" \
           "#{block("plain\n", '')}#{block("int c;\n")}"
    assert_equal [[6, "int a;\nint b;\n"], [17, "int c;\n"]], places(GuideExamples.examples('README.md', text))
  end

  def test_it_takes_the_blocks_of_every_name_of_the_language
    text = %w[cpp c++ C++ cxx cc].map { |kind| block("int a;\n", kind) }.join + block("int b;\n", ' cpp ')
    assert_equal 6, GuideExamples.examples('README.md', text).size
    others = %w[c css cppx bash cmake text].map { |kind| block("int a;\n", kind) }.join
    assert_empty GuideExamples.examples('README.md', others)
  end

  def test_it_takes_the_block_of_an_item_of_a_list
    text = "* An item:\n\n  ```cpp\n  int main()\n  {\n    return 0;\n  }\n  ```\n\n* ```cpp\n  int a;\n  ```\n"
    assert_equal [[4, "int main()\n{\n  return 0;\n}\n"], [11, "int a;\n"]],
                 places(GuideExamples.examples('README.md', text))
  end

  def test_a_block_that_does_not_end_is_an_error
    error = assert_raises(RuntimeError) { GuideExamples.examples('README.md', "text\n```cpp\nint a;\n") }
    assert_match(/README\.md:2: /, error.message)
  end

  # As in CommonMark: one of the same character, at least as long
  def test_the_fence_that_ends_a_block_is_one_as_that_which_opens_it
    { "```cpp\nint a;\n````\nint b;\n" => "int a;\n", "```cpp\nint a;\n```  \n" => "int a;\n",
      "````cpp\n```\nint a;\n````\n" => "```\nint a;\n", "~~~cpp\n```\nint a;\n~~~~\n" => "```\nint a;\n",
      "```cpp\n~~~\n``\n``` c\n```\n" => "~~~\n``\n``` c\n" }.each do |text, code|
      assert_equal [code], GuideExamples.examples('README.md', text).map(&:code), text
    end
    ["```cpp\nint a;\n``\n", "````cpp\nint a;\n```\n", "```cpp\nint a;\n~~~\n", "```cpp\nint a;\n@endcode\n"].each do |text|
      assert_raises(RuntimeError, text) { GuideExamples.examples('README.md', text) }
    end
    assert_raises(RuntimeError) { GuideExamples.examples('a.H', "/**\n *  @code\n *  int a;\n *  ```\n */\n") }
  end

  # A block of another language is skipped whole: a fence of C++ in it is
  # text, as where a guide shows how a block is written
  def test_a_block_of_another_language_is_text_with_its_fences
    { "~~~text\n```cpp\nno\n```\n~~~\n" => [], "````markdown\n```cpp\nno\n```\n````\n" => [],
      "```\n~~~cpp\nno\n~~~\n```\n" => [], "~~~\n```cpp\nno\n```\n~~~\n```cpp\nint a;\n```\n" => ["int a;\n"],
      "```cpp\nint a;\n```\n~~~ text\n```c++\nno\n```\n~~~\n~~~cpp\nint b;\n~~~\n" => ["int a;\n", "int b;\n"],
      "``` a`b\n```cpp\nint a;\n```\n" => ["int a;\n"], "~~~ a`b\n```cpp\nno\n```\n~~~\n" => [] }.each do |text, code|
      assert_equal code, GuideExamples.examples('README.md', text).map(&:code), text
    end
    header = "/**\n *  @code{.sh}\n *  ```cpp\n *  no\n *  ```\n *  @endcode\n *  @code{.cpp}\n *  int a;\n *  @endcode\n */\n"
    assert_equal ["int a;\n"], GuideExamples.examples('a.H', header).map(&:code)
    error = assert_raises(RuntimeError) { GuideExamples.examples('README.md', "text\n~~~text\n```cpp\nint a;\n```\n") }
    assert_match(/README\.md:2: /, error.message)
  end

  def test_it_takes_the_examples_of_the_comments_of_a_header_without_their_margin
    text = <<~CPP
      /** A function.
       *
       *  @code
       *  int a = 1;
       *    *p = a;
       *
       *  @endcode
       *  ```cpp
       *  int b;
       *  ```
       */
      int f();
      /** @code is not a mark here.

          @code{.cpp}
          int c;
          @endcode
      */
    CPP
    assert_equal [[4, "int a = 1;\n  *p = a;\n\n"], [9, "int b;\n"], [16, "int c;\n"]],
                 places(GuideExamples.examples('a.H', text))
  end

  # Up to the column of the mark that opens a block, a line of its code
  # loses its spaces, and only them: a * that begins it is code
  def test_a_line_of_code_keeps_what_is_not_a_space_before_the_column_of_the_fence
    text = "  ```cpp\nint x = 0, *p = &x;\n*p += 1;\n \t*p += 2;\n    x;\n  ```\n"
    assert_equal ["int x = 0, *p = &x;\n*p += 1;\n*p += 2;\n  x;\n"], GuideExamples.examples('README.md', text).map(&:code)
    header = "/**\n *  @code\n * *p += 1;\n *\t*p += 2;\n *    x;\n *  @endcode\n */\n"
    assert_equal ["*p += 1;\n*p += 2;\n  x;\n"], GuideExamples.examples('a.H', header).map(&:code)
  end

  # As Doxygen 1.9.8 reads a comment: the *s that begin a line of it are a
  # margin, unless a name or a ( follows them, as in the code *p = 1
  def test_a_star_that_a_name_follows_is_code_in_a_comment
    text = "/**\n    @code\n    *p = 1;\n    * margin\n    *(p + 1) = 2;\n    **q = 3;\n    @endcode\n*/\n" \
           "/**\n *  @code\n * *p = 4;\n *  *(p) = 5;\n ** x;\n *  @endcode\n */\n"
    assert_equal ["*p = 1;\nmargin\n*(p + 1) = 2;\n**q = 3;\n", "*p = 4;\n*(p) = 5;\nx;\n"],
                 GuideExamples.examples('a.H', text).map(&:code)
  end

  # As GitHub shows them: a block in a quote loses its marks, each a > and
  # one space after it, if there is one, and ends with the quote; in the
  # first line of an item of a list, its mark is a margin
  def test_it_takes_the_blocks_of_quotes_and_of_items_of_lists_of_every_kind
    { "> ```cpp\n> int a;\n>\n> ```\n" => ["int a;\n\n"], ">```cpp\n>int a;\n>```\n" => ["int a;\n"],
      ">```cpp\n>  int a;\n>```\n" => [" int a;\n"],
      "> > ```cpp\n> > int a;\n> > > b;\n> > ```\n" => ["int a;\n> b;\n"],
      "> ```cpp\n> int a;\ntext\n```cpp\nint b;\n```\n" => ["int a;\n", "int b;\n"],
      "> ```cpp\n> int a;\n```cpp\nint b;\n```\n" => ["int a;\n", "int b;\n"],
      "- ```cpp\n  int a;\n  ```\n" => ["int a;\n"], "+ ```cpp\n  int a;\n  ```\n" => ["int a;\n"],
      "1. ```cpp\n   int a;\n   ```\n" => ["int a;\n"], "10) ```cpp\n    int a;\n    ```\n" => ["int a;\n"],
      "- 1. ```cpp\n     int a;\n     ```\n" => ["int a;\n"], "> - ```cpp\n>   int a;\n>   ```\n" => ["int a;\n"],
      "- ~~~text\n  ```cpp\n  no\n  ```\n  ~~~\n" => [],
      "  > ```cpp\n   >  int a;\n  > ```\n" => [" int a;\n"] }.each do |text, code|
      assert_equal code, GuideExamples.examples('README.md', text).map(&:code), text
    end
    assert_equal [[2, "int a;\n"], [6, "int b;\n"]],
                 places(GuideExamples.examples('README.md', "> ```cpp\n> int a;\ntext\n\n```cpp\nint b;\n```\n"))
  end

  # The language is the first word after the fence, as GitHub takes it
  def test_the_language_is_the_first_word_after_the_fence
    text = "```cpp title=a.cc\nint a;\n```\n~~~ c++ {.numberLines}\nint b;\n~~~\n```text cpp\nno\n```\n"
    assert_equal ["int a;\n", "int b;\n"], GuideExamples.examples('README.md', text).map(&:code)
  end

  # In a header, as Doxygen reads them: \code as @code, the names of C++ in
  # braces, and the comments of lines
  def test_it_takes_the_examples_of_every_kind_of_comment_and_command
    text = "/// \\code\n/// int a;\n/// \\endcode\n//! @code{.cc}\n//!   int b;\n//! @endcode\n" \
           "/*! ```c++\n int c;\n ``` */\n/* @code{.CPP}\n   int d;\n   @endcode */\n/// @code{.py}\n/// no\n/// @endcode\n"
    assert_equal [[2, "int a;\n"], [5, "  int b;\n"], [8, "int c;\n"], [11, "  int d;\n"]],
                 places(GuideExamples.examples('a.H', text))
  end

  # In a header, only its comments: a fence in a literal or in code is text
  def test_what_is_out_of_the_comments_of_a_header_is_not_read
    text = "auto s = R\"(\n```cpp\nno;\n```\n)\";\n/** @code\n int a;\n @endcode */\n"
    assert_equal [[7, "int a;\n"]], places(GuideExamples.examples('a.H', text))
  end

  def test_a_block_with_a_main_is_a_program_as_it_is
    ["#include <a.H>\nint main () {}\n", "#include <a.H>\n\n  int\nmain(int argc, char ** argv) {}\n",
     "auto main() -> int {}\n", "// /*\nint main()\n{\n}\n// */\n", "auto s = \"/*\";\nint main()\n{\n}\n// */\n",
     "int m = '/*';\nint main()\n{\n}\n// */\n", "/* a */ int main() /* b */ {}\n", "int/**/main() {}\n",
     "auto s = R\"(x)\";\nint main() { auto t = R\"(y)\"; }\n", "int \\\nmain() {}\n"].each do |code|
      assert_equal "#line 7 \"README.md\"\n#{code}",
                   GuideExamples.program(GuideExamples::Example.new('README.md', 7, code))
    end
  end

  # Its lines up to the last #include stay above: in their order, as what an
  # #include may take from a #define
  def test_one_without_it_is_the_body_of_a_function_with_the_same_lines
    code = "#define B <b.H>\n#include <a.H>\n\n # include B\nint domain(2);\nf();\n"
    assert_equal <<~CPP, GuideExamples.program(GuideExamples::Example.new('README.md', 7, code))
      #line 7 "README.md"
      #define B <b.H>
      #include <a.H>

       # include B
      int main()
      {
      #line 11 "README.md"
      int domain(2);
      f();
      }
    CPP
  end

  # That the first `above` lines of the fragment `code` stay above main, and
  # the others are its body, with the lines of the guide
  def assert_above(code, above)
    lines = code.lines
    assert_equal "#line 7 \"README.md\"\n#{lines.take(above).join}int main()\n{\n" \
                 "#line #{7 + above} \"README.md\"\n#{lines.drop(above).join}}\n",
                 GuideExamples.program(GuideExamples::Example.new('README.md', 7, code)), code
  end

  # A group of #if with an #include in it stays above whole, whether its
  # condition holds or not: main does not begin in it
  def test_a_group_of_if_with_an_include_stays_above_whole
    { "#if 0\n#include <a.H>\n#endif\nreturn 0;\n" => 3,
      "#ifdef A\n# include <a.H>\n#elif B\n#include <b.H>\n#else\nint c;\n#endif\nf();\n" => 7,
      "#ifndef A\n#if B\n#include <a.H>\n#endif\nint g();\n#endif\ng();\n" => 6,
      "#if A\n#include <a.H>\n#endif\n#if B\nint x;\n#endif\nf();\n" => 3,
      "#include <a.H>\n#if B\nint x;\n#endif\nf();\n" => 1, "#if A\n#include <a.H>\nf();\n" => 2 }.each do |code, above|
      assert_above(code, above)
    end
  end

  # A directive in a comment or in a literal is text, and main does not begin
  # in a comment that goes on past the last #include
  def test_a_directive_in_a_comment_or_a_literal_is_text
    { "#if A\n/*\n#endif\n*/\n#include <a.H>\n#endif\nf();\n" => 6,
      "#include <a.H>\nauto s = R\"(\n#include <b.H>\n)\";\nf();\n" => 1,
      "#define B 1\n#include <a.H> /* the graphs\n  of\n  Aleph */\nf();\n" => 4,
      "#if A /* a\n*/\n#include <a.H>\n#endif // b\nf(); /* c\n*/\n" => 4 }.each do |code, above|
      assert_above(code, above)
    end
  end

  # A line that ends in a backslash goes on in the next one, as the compiler
  # joins them, also with spaces after the backslash: main does not begin in
  # a directive, a comment or a group of #if that goes on
  def test_main_does_not_begin_in_a_line_that_goes_on
    { "#include \\\n<iostream>\nstd::cout << 1;\n" => 2, "#include \\  \n<a.H>\nf();\n" => 2,
      "#include <a.H> // a \\\nstill the comment\nf();\n" => 2,
      "#if A \\\n  and B\n#include <a.H>\n#endif \\\n\nf();\n" => 5 }.each do |code, above|
      assert_above(code, above)
    end
  end

  def test_what_only_names_main_is_the_body_of_a_function
    ["// main()\nreturn 0;\n", "// int main() comes later\nint a;\n", "domain(2);\n", "x = main();\n",
     "std::cout << \"int main()\";\n", "struct S { int main() { return 0; } };\nreturn S().main();\n",
     "auto s = \"\\\\\"; /* \" x\nint main() {}\n*/\nreturn 0;\n", "char b = '\\\\'; /* ' x\nint main() {}\n*/\nreturn 0;\n",
     "/*\nint main()\n*/\nreturn 0;\n", "auto s = R\"(\nint main()\n)\";\n",
     "auto s = u8R\"x(\n)\"\nint main()\n)x\";\n", "auto s = \"a\\\nint main()\";\n",
     "auto a = uR\"(\nint main()\n)\";\nauto b = UR\"(\nint main()\n)\";\nauto c = LR\"(\nint main()\n)\";\n"].each do |code|
      assert_equal "#line 7 \"README.md\"\nint main()\n{\n#line 7 \"README.md\"\n#{code}}\n",
                   GuideExamples.program(GuideExamples::Example.new('README.md', 7, code))
    end
  end

  # A block may be a program if it names main, out of its comments and
  # literals; else it is only a body
  def test_a_block_that_does_not_name_main_has_one_way
    sizes = { "int a;\n" => 1, "domain(2);\n" => 1, "// main()\nreturn 0;\n" => 1, "auto s = \"main\";\n" => 1,
              "x = main();\n" => 2, "#define M main\nint M() {}\n" => 2, "signed main() {}\n" => 2, "int main() {}\n" => 2 }
    sizes.each do |code, size|
      assert_equal size, GuideExamples.ways(GuideExamples::Example.new('README.md', 7, code)).size, code
    end
  end

  def test_the_example_of_a_header_has_the_header
    source = GuideExamples.program(GuideExamples::Example.new('a.H', 7, "int a;\n"))
    assert source.start_with?("#include <iostream>\n#include <a.H>\nusing namespace Aleph;\n"), source
  end

  def test_the_same_code_in_two_guides_is_one_unit
    examples = [['README.md', 3, 'a'], ['README.es.md', 5, 'a'], ['README.es.md', 9, 'b']]
               .map { |e| GuideExamples::Example.new(*e) }
    assert_equal [%w[README.md:3 README.es.md:5], %w[README.es.md:9]],
                 GuideExamples.example_units(examples).map(&:places)
  end

  # That of a header is compiled with the header, and that of a guide is not
  def test_the_same_code_in_a_guide_and_in_a_header_is_not_one_unit
    examples = [['README.md', 3], ['a.H', 5], ['a.H', 9], ['b.H', 5]]
               .map { |file, line| GuideExamples::Example.new(file, line, "int a;\n") }
    units = GuideExamples.example_units(examples)
    assert_equal [%w[README.md:3], %w[a.H:5 a.H:9], %w[b.H:5]], units.map(&:places)
    assert_equal [nil, 'a.H', 'b.H'], units.map { |unit| unit.source[/#include <(\w\.H)>/, 1] }
  end

  def test_the_name_that_a_declaration_takes
    { 'Dijkstra_Min_Paths' => 'Dijkstra_Min_Paths', 'find_bridges()' => 'find_bridges',
      'planar_drawing(result, options)' => 'planar_drawing', 'Gen_Polynomial<C>' => 'Gen_Polynomial',
      'Aleph::Generator<T>' => 'Generator', 'CA::Dense_Cell_Storage::view()' => 'CA::Dense_Cell_Storage',
      'Aleph::CA::Lattice' => 'CA::Lattice', 'File_B_Tree<...>::Read_Only' => 'File_B_Tree',
      'Scene::draw()' => 'Scene', 'Aleph::CA' => nil, '...' => nil, '*_maximum_flow()' => nil, 'a b' => nil,
      '-DBUILD' => nil, '' => nil }.each do |text, name|
      name.nil? ? assert_nil(GuideExamples.name_of(text), text) : assert_equal(name, GuideExamples.name_of(text), text)
    end
  end

  def test_it_takes_the_names_of_the_rows_that_have_a_header
    text = <<~MD
      | Header | Function | Description |
      |--------|----------|-------------|
      | `a.H` | `f()`, `G<A, B>` and ... | Not `this()` |
      | `Tree` | `b.H` | Not `this()` |
      | `a.H` | `h()` \\| `i()` | Two |
      | `example.cc` | `j()` | No header |
      `a.H` gives `k()`
    MD
    assert_equal [[3, %w[a.H], 'f'], [3, %w[a.H], 'G'], [4, %w[b.H], 'Tree'], [5, %w[a.H], 'h'], [5, %w[a.H], 'i']],
                 GuideExamples.table_names('README.md', text).map { |row| row.drop(1) }
  end

  # A cell of headers may have links, and more than one header, apart by
  # commas, slashes or words; a cell with other text is not one
  def test_a_cell_of_headers_may_have_links_and_more_than_one
    text = <<~MD
      | [`a.H`](a.H) | `f()` |
      | `a.H`, `b.H` | `g()` |
      | `a.H` / [`b.H`](docs/b.md#b) or `c.H` | `h()` |
      | `a.H` `b.H` y `c.H` & `d.H` | `i()` |
      | `a.H` gives | `no()` |
      | [`a.H`](a.H) and more | `no()` |
      | [the `a.H`](a.H) | `no()` |
      | see `a.H` | `no()` |
    MD
    assert_equal [[1, %w[a.H], 'f'], [2, %w[a.H b.H], 'g'], [3, %w[a.H b.H c.H], 'h'], [4, %w[a.H b.H c.H d.H], 'i']],
                 GuideExamples.table_names('README.md', text).map { |row| row.drop(1) }
    assert_equal "#include <a.H>\n#include <b.H>\nusing namespace Aleph;\nnamespace guide\n{\n" \
                 "#line 2 \"README.md\"\nusing ::g;\n}\n",
                 GuideExamples.table_units([['README.md', 2, %w[a.H b.H], 'g']]).first.source
  end

  # A row in a block of code, of any language, is text
  def test_a_row_in_a_block_of_code_is_text
    text = "```text\n| `a.H` | `f()` |\n```\n| `b.H` | `g()` |\n```cpp\n| `c.H` | `h()` |\n```\n" \
           "> ```\n> | `d.H` | `i()` |\n| `e.H` | `j()` |\n"
    assert_equal [[4, %w[b.H], 'g'], [10, %w[e.H], 'j']],
                 GuideExamples.table_names('README.md', text).map { |row| row.drop(1) }
  end

  def test_a_tree_whose_examples_compile_passes
    status, out = gate({ 'README.es.md' => block(PROGRAM) + block(FRAGMENT) + "`thing_example.cc`\n",
                         'net_apps.H' => header_with("std::cout << twice(2);\n") })
    assert_equal 0, status, out
    assert_match(/\Aguides: 4 examples, 3 different, compiled .*; 5 names of 1 headers$/, out)
    assert_match(/^\[ok\]/, out)
  end

  def test_an_example_that_does_not_compile_fails_with_its_line
    status, out = gate({ 'README.md' => "text\n#{block("#include <Thing.H>\nint main()\n{\n  thrice(1);\n}\n")}" })
    assert_equal 1, status
    assert_match(/^\[fail\] README\.md:3: the example does not compile: README\.md:6:3: error: .*thrice/, out)
    refute_match(/^\[ok\]/, out)
  end

  def test_a_fragment_that_uses_what_it_does_not_have_fails_with_its_line
    status, out = gate({ 'README.es.md' => "text\n#{block("#include <Thing.H>\n\nauto x = thing.get();\n")}" })
    assert_equal 1, status
    assert_match(/^\[fail\] README\.es\.md:3: the example does not compile: README\.es\.md:5:10: error: .*thing/, out)
  end

  def test_an_example_of_a_header_that_does_not_compile_fails_with_its_line
    status, out = gate({ 'tpl_netcapgraph.H' => header_with("thrice(1);\n") })
    assert_equal 1, status
    assert_match(/^\[fail\] tpl_netcapgraph\.H:4: the example does not compile: tpl_netcapgraph\.H:4:1: error: /, out)
  end

  def test_the_names_that_a_header_does_not_have_fail_one_by_one
    status, out = gate({ 'README.es.md' => "| `Thing.H` | `thrice()`, `twice()` | |\n| `Other` | `Thing.H` | |\n" })
    assert_equal 1, status
    assert_match(/^\[fail\] a table .*: README\.es\.md:1:\d+: error: .*thrice/, out)
    assert_match(/^\[fail\] a table .*: README\.es\.md:2:\d+: error: .*Other/, out)
    assert_equal 2, out.scan('[fail]').size, out
  end

  # The names of a row of several headers, or of a header with a link, are
  # checked: each has to be in one of its headers
  def test_a_name_of_a_row_of_headers_has_to_be_in_one_of_them
    rows = "| `Other.H`, [`Thing.H`](Thing.H) | `twice()`, `Other` | |\n| [`Thing.H`](Thing.H) | `thrice()` | |\n"
    status, out = gate({ 'README.es.md' => rows, 'Other.H' => "struct Other {};\n" })
    assert_equal 1, status, out
    assert_match(/^\[fail\] a table .*: README\.es\.md:2:\d+: error: .*thrice/, out)
    assert_equal 1, out.scan('[fail]').size, out
  end

  # An example passes if it compiles in one of its two ways, whichever it
  # seems to be: a program whose main() does not begin a line, or a body
  # with something called main that begins one
  def test_with_run_an_example_that_ends_well_in_the_other_way_passes
    programs = ["int one() { return 0; } int main() { return one(); }\n", "signed main() {}\n",
                "[[maybe_unused]] int main() {}\n", "#define MAIN main\nint MAIN() {}\n"]
    bodies = ["struct S\n{\n  int main() { return 0; }\n};\nreturn S().main();\n",
              "#if 0\nint main() {}\n#endif\nreturn 0;\n"]
    status, out = run_gate({ 'README.md' => (programs + bodies).map { |code| block(code) }.join })
    assert_equal 0, status, out
    assert_match(/\Aguides: 7 examples, 7 different, compiled and run/, out)
  end

  # A block of declarations that does not name main() compiles out of a
  # function, but it is only a body, as it is with --run, where it would not
  # link as a program
  def test_a_block_that_does_not_name_main_fails_as_a_body
    code = "template <class T> T same(T x) { return x; }\nint one = same(1);\n"
    status, out = gate({ 'README.md' => "text\n#{block(code)}" })
    assert_equal 1, status, out
    assert_match(/^\[fail\] README\.md:3: the example does not compile: README\.md:3:\d+: error: /, out)
  end

  # If it compiles in neither way, the errors are those of the first one; if
  # the other one compiles, how its run ends
  def test_an_example_that_fails_in_the_other_way_fails_by_it
    status, out = run_gate({ 'README.md' => "text\n#{block("signed main() { return 3; }\n")}" \
                                            "#{block("int one() { return 0; } int main() { return two(); }\n")}" })
    assert_equal 1, status, out
    assert_match(/^\[fail\] README\.md:3: the example ends with the status 3: $/, out)
    assert_match(/^\[fail\] README\.md:6: the example does not compile: README\.md:6:\d+: error: (?!.*two)/, out)
    assert_equal 2, out.scan('[fail]').size, out
  end

  def test_a_file_that_is_not_in_the_tree_fails
    there = { 'Tests/thing_test.cc' => "\n", 'Examples/Other.H' => "\n" }
    names = "`Thing.H`, `thing_example.cc`,\n`thing_test.cc` and `Other.H`"
    assert_equal 0, gate(there.merge('README.es.md' => names)).first
    status, out = gate(there.merge('README.es.md' => "#{names}\n| `None.H` | no names |\n| `none.cc`, `No-ne.C` |\n"))
    assert_equal 1, status
    assert_equal ['[fail] README.es.md:3: there is no file None.H', '[fail] README.es.md:4: there is no file No-ne.C',
                  '[fail] README.es.md:4: there is no file none.cc'], out.lines(chomp: true).grep(/fail/)
  end

  def test_the_options_of_the_environment_reach_the_compiler
    guide = { 'README.es.md' => block("#ifndef ASKED\n#error not asked\n#endif\nint a;\n") }
    assert_equal 1, gate(guide).first
    assert_equal 0, gate(guide, env: { 'CXXFLAGS' => '-DASKED=1 -O1' }).first
  end

  # The gate with a compiler that reads its input and runs `command`, of sh
  def gate_with_compiler(command, env: {})
    Dir.mktmpdir do |dir|
      compiler = File.join(dir, 'cxx')
      File.write(compiler, "#!/bin/sh\ncat > /dev/null\n#{command}\n")
      File.chmod(0o755, compiler)
      return gate({}, '--cxx', compiler, env: env)
    end
  end

  # GCC writes "error:" in the language of the locale, if it has its catalog
  def test_the_compiler_runs_in_the_c_locale
    status, out = gate_with_compiler('echo "a.H:1: error: in $LC_ALL"; exit 1', env: { 'LC_ALL' => 'es_ES.UTF-8' })
    assert_equal 1, status
    assert_equal ['in C'], out.scan(/error: (in .*)/).flatten.uniq
  end

  def test_a_compiler_that_dies_without_an_error_fails_the_examples_and_the_tables
    ['echo out of memory; exit 3', 'kill -9 $$'].each do |command|
      status, out = gate_with_compiler(command)
      assert_equal 1, status
      assert_equal %w[README.md:4 a], out.scan(/^\[fail\] (README\.md:4|a)\b/).flatten.sort, out
    end
  end

  def test_every_item_is_done_with_any_number_of_threads
    [0, 1, 2, 9].each do |jobs|
      squares = GuideExamples.in_parallel([1, 2, 3, 4, 5], jobs) { |x| x * x }
      assert_equal [[1, 1], [2, 4], [3, 9], [4, 16], [5, 25]], squares.sort
    end
    assert_empty GuideExamples.in_parallel([], 2) { |x| x }
  end

  def test_with_run_the_examples_that_end_well_pass
    status, out = run_gate({ 'README.es.md' => block(FRAGMENT) })
    assert_equal 0, status, out
    assert_match(/compiled and run with/, out)
  end

  # The last #include in a group whose condition does not hold, in one whose
  # condition holds, and with a comment that goes on past it and one with a
  # main()
  def test_with_run_a_fragment_with_its_includes_in_groups_of_if_passes
    inactive = "#include <Thing.H>\n#if 0\n#include <missing.H>\n#endif\nreturn Aleph::twice(1) == 2 ? 0 : 1;\n"
    active = "#if 1\n#include <Thing.H>\n#endif\nint four = Aleph::twice(2);\nreturn four == 4 ? 0 : 1;\n"
    commented = "#include <Thing.H> /* the twice\n   of Aleph */\n/*\nint main() {}\n*/\nreturn Aleph::twice(2) == 4 ? 0 : 1;\n"
    status, out = run_gate({ 'README.md' => block(inactive) + block(commented), 'README.es.md' => block(active) })
    assert_equal 0, status, out
  end

  # A fragment whose last #include goes on in the next line
  def test_with_run_a_fragment_with_a_directive_that_goes_on_passes
    status, out = run_gate({ 'README.md' => block("#include \\\n<Thing.H>\nreturn Aleph::twice(1) == 2 ? 0 : 1;\n") })
    assert_equal 0, status, out
  end

  def test_with_run_an_example_fails_by_its_status_by_a_signal_and_by_its_time
    { "int main() { return 3; }\n" => /ends with the status 3: /,
      "int main() { return 124; }\n" => /ends with the status 124: /,
      "#include <cstdlib>\nint main() { std::abort(); }\n" => /ends with the signal 6: /,
      "int main() { for (volatile int i = 0; ; ) i = 1; }\n" => /does not end in 2 s: /,
      # One that does not end when it is asked to is killed, and one that
      # ends well when it is asked to is out of time all the same
      "#include <csignal>\nint main() { std::signal(SIGTERM, SIG_IGN); for (volatile int i = 0; ; ) i = 1; }\n" =>
        /does not end in 2 s: /,
      "#include <csignal>\n#include <cstdlib>\n" \
      "int main() { std::signal(SIGTERM, [](int) { std::_Exit(0); }); for (volatile int i = 0; ; ) i = 1; }\n" =>
        /does not end in 2 s: /,
      "#include <Thing.H>\nnamespace Aleph { int none(); }\nint main() { return Aleph::none(); }\n" =>
        /does not compile: .*undefined reference/ }.each do |code, reason|
      assert_equal 0, gate({ 'README.es.md' => block(code) }).first, 'it compiles'
      status, out = run_gate({ 'README.es.md' => block(code) }, '--timeout', '2')
      assert_equal 1, status, code
      assert_match(reason, out)
      assert_equal 1, out.scan('[fail]').size, out
    end
  end

  def test_run_needs_the_library
    status, out = gate({}, '--run')
    assert_equal 1, status
    assert_match(/--library/, out)
  end

  # A script of sh in `dir`, which `run` starts as a program
  def script(dir, text)
    path = File.join(dir, 'example')
    File.write(path, "#!/bin/sh\n#{text}")
    File.chmod(0o755, path)
    path
  end

  def seconds_of
    start = Process.clock_gettime(Process::CLOCK_MONOTONIC)
    result = yield
    [Process.clock_gettime(Process::CLOCK_MONOTONIC) - start, result]
  end

  # What a program leaves in its group when it ends is killed, and what keeps
  # its output open out of the group is not waited for longer than GRACE. The
  # program ends when the one that leaves the group says that it is out
  def test_run_waits_for_nothing_that_the_program_leaves
    Dir.mktmpdir do |dir|
      program = script(dir, "(sleep 2; touch alive) &\nsetsid sh -c 'touch out; exec sleep 6' &\n" \
                            "until [ -e out ]; do sleep 0.05; done\necho done\n")
      elapsed, (output, status, late) = seconds_of { GuideExamples.run(program, dir, 30) }
      assert_equal ["done\n", 0, false], [output, status.exitstatus, late]
      assert_operator elapsed, :>=, GuideExamples::GRACE
      assert_operator elapsed, :<, GuideExamples::GRACE + 1.5
      sleep 3
      refute File.exist?("#{dir}/alive"), 'what it left in its group runs on'
    end
  end

  # Out of time, its group is asked to end, and killed GRACE seconds later.
  # What it writes is there, but for the last KEPT bytes
  def test_run_ends_the_group_of_a_program_out_of_time
    Dir.mktmpdir do |dir|
      program = script(dir, "trap 'echo asked; exit 0' TERM\necho begun\nsleep 30 &\nwait\n")
      elapsed, (output, status, late) = seconds_of { GuideExamples.run(program, dir, 1) }
      assert_equal ["begun\nasked\n", 0, true], [output, status.exitstatus, late]
      assert_operator elapsed, :<, 1 + GuideExamples::GRACE
      program = script(dir, "trap '' TERM\nhead -c 70000 /dev/zero | tr '\\0' a\necho; echo end\nsleep 30\n")
      elapsed, (output, status, late) = seconds_of { GuideExamples.run(program, dir, 1) }
      assert_equal [9, true], [status.termsig, late]
      assert_equal "#{'a' * (GuideExamples::KEPT - 5)}\nend\n", output
      assert_operator elapsed, :>=, 1 + GuideExamples::GRACE
    end
  end

  # A program reads nothing, even if the gate has an input open, and what it
  # writes that is not UTF-8 is a ?
  def test_run_gives_nothing_to_read_and_takes_any_byte
    Dir.mktmpdir do |dir|
      reader, writer = IO.pipe
      input = $stdin.dup
      $stdin.reopen(reader)
      output, status, late = GuideExamples.run(script(dir, "cat; printf 'end \\377\\n'\n"), dir, 3)
      assert_equal ["end ?\n", 0, false], [output, status.exitstatus, late]
    ensure
      $stdin.reopen(input) if input
      [reader, writer, input].each { |io| io&.close }
    end
  end

  # A program that does not begin gives its error, and no other
  def test_run_of_a_program_that_does_not_begin_gives_its_error
    Dir.mktmpdir do |dir|
      assert_raises(Errno::ENOENT) { GuideExamples.run(File.join(dir, 'none'), dir, 1) }
    end
  end

  # Whether a process runs: not if it is gone, nor if it is a zombie, which
  # waits for its parent
  def running?(pid)
    File.read("/proc/#{pid}/stat").rpartition(')').last.lstrip[0] != 'Z'
  rescue Errno::ENOENT, Errno::ESRCH
    false
  end

  # If the gate stops while an example runs, as with ^C, the example stops
  # with it, though it is in a group of its own, where the signal does not
  # reach it
  def test_an_example_that_runs_stops_with_the_gate
    Dir.mktmpdir do |dir|
      mark = File.join(dir, 'pid')
      code = "#include <fstream>\n#include <unistd.h>\n\nint main()\n{\n" \
             "  std::ofstream(\"#{mark}\") << getpid() << '\\n';\n  pause();\n}\n"
      with_library do |library|
        tree({ 'README.md' => "text\n#{block(code)}" }) do |root|
          gate = Process.detach(Process.spawn('ruby', SCRIPT, '--root', root, '--cxx', CXX, '--jobs', '1', '--run',
                                              '--library', library, %i[out err] => File::NULL))
          sleep 0.05 until File.size?(mark) or not gate.alive?
          assert File.size?(mark), 'the gate ends before the example begins'
          example = File.read(mark).to_i
          Process.kill('INT', gate.pid)
          gate.join
          deadline = Process.clock_gettime(Process::CLOCK_MONOTONIC) + 5
          sleep 0.05 while running?(example) and Process.clock_gettime(Process::CLOCK_MONOTONIC) < deadline
          refute running?(example), 'the example runs on'
        ensure
          Process.kill('KILL', gate.pid) if gate&.alive?
          Process.kill('KILL', -example) if example and running?(example)
        end
      end
    end
  end

  # The files that an example writes go with its directory
  def test_an_example_runs_in_a_directory_of_its_own
    code = "#include <filesystem>\n#include <fstream>\nint main()\n{\n  std::ofstream(\"left.txt\") << 1;\n" \
           "  return std::filesystem::exists(\"README.md\");\n}\n"
    Dir.mktmpdir do |dir|
      Dir.chdir(dir) { assert_equal 0, run_gate({ 'README.es.md' => block(code) }).first }
      assert_empty Dir.children(dir)
    end
  end
end
