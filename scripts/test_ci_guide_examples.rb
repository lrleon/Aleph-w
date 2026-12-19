#!/usr/bin/env ruby
# frozen_string_literal: true

require 'fileutils'
require 'minitest/autorun'
require 'open3'
require 'tmpdir'
require_relative 'ci_guide_examples'

# Tests of the gate of the examples of the guides: of its parts, on texts,
# and of the whole of it, on small trees that the compiler of the machine
# compiles, links and runs. The trees go in TMPDIR, whose name has to be
# valid UTF-8, as in the CI: the gate stops on an argument that is not
# valid in its encoding, and some tests run it with UTF-8, also in a
# locale of Latin-1 (Codex, round 11)
class TestCiGuideExamples < Minitest::Test
  SCRIPT = File.join(__dir__, 'ci_guide_examples.rb')
  CXX = ENV.fetch('CXX', 'g++')
  # The seconds that a run of the gate may take in a test: one that takes
  # more, as one that waits for an example that does not end, fails the
  # test that runs it, and does not keep the suite waiting
  GATE_LIMIT = 120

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
  # What goes above the rows of a table: its head and its row of dashes
  HEAD = "| Header | Names | What |\n|--------|-------|------|\n"

  def block(code, kind = 'cpp')
    "```#{kind}\n#{code}```\n"
  end

  # A header whose comment has an example
  def header_with(code)
    "#include <Thing.H>\n/** @file\n *  @code\n *  #{code} *  @endcode\n */\n"
  end

  # A tree with what the gate reads: `files` go over the guides and the
  # headers that pass; one that is nil is not there, and one that is
  # :folder is a folder. It is in a folder named `folder`, if it gives one,
  # joined as bytes: in the locale C, the name of TMPDIR comes as bytes
  def tree(files = {}, folder: nil)
    defaults = { 'README.md' => "# Guide\n\n#{block(PROGRAM)}\n#{HEAD}#{ROW}", 'README.es.md' => block(PROGRAM),
                 'Thing.H' => THING, 'net_apps.H' => "/* Nothing */\n", 'tpl_netcapgraph.H' => "/* Nothing */\n",
                 'Examples/thing_example.cc' => "int main() {}\n" }
    Dir.mktmpdir do |base|
      root = folder ? File.join(base.b, folder.b) : base
      FileUtils.mkdir_p(root)
      defaults.merge(files).each do |path, text|
        next if text.nil?

        place = File.join(root, path)
        FileUtils.mkdir_p(text == :folder ? place : File.dirname(place))
        File.binwrite(place, text) unless text == :folder
      end
      yield root
    end
  end

  # The gate on a tree: its exit status and what it prints. One that does
  # not end in GATE_LIMIT seconds is stopped as with ^C, which ends what it
  # runs, and killed if it is still there 5 seconds later
  def gate(files, *args, env: {}, folder: nil)
    tree(files, folder: folder) do |root|
      Open3.popen2e(env, 'ruby', SCRIPT, '--root', root, '--cxx', CXX, '--jobs', '2', *args) do |input, output, waiter|
        input.close
        printed = Thread.new { output.binmode.read.force_encoding(Encoding::UTF_8) }
        return [waiter.value.exitstatus, printed.value] if waiter.join(GATE_LIMIT)

        begin
          Process.kill('INT', waiter.pid)
          Process.kill('KILL', waiter.pid) unless waiter.join(5)
        rescue Errno::ESRCH
          nil
        end
        printed.join(5)
        flunk "the gate does not end in #{GATE_LIMIT} s"
      end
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
    # With no more than three spaces before the column of the fence that opens
    # it: with four, as in a comment of C++, it is code
    { "~~~cpp\n/*\n    ~~~\n*/\nint a;\n~~~\n" => "/*\n    ~~~\n*/\nint a;\n", "~~~cpp\nint a;\n   ~~~\n" => "int a;\n",
      "- ~~~cpp\n  int a;\n     ~~~\n" => "int a;\n", "> ```cpp\n> int a;\n>     ```\n> ```\n" => "int a;\n    ```\n" }
      .each do |text, code|
      assert_equal [code], GuideExamples.examples('README.md', text).map(&:code), text
    end
    assert_raises(RuntimeError) { GuideExamples.examples('README.md', "- ~~~cpp\n  int a;\n      ~~~\n") }
    assert_raises(RuntimeError) { GuideExamples.examples('a.H', "/**\n *  @code\n *  int a;\n *  ```\n */\n") }
  end

  # A block of another language is skipped whole: a fence of C++ in it is
  # text, as where a guide shows how a block is written. In a header, a
  # fence in a block stops the gate
  def test_a_block_of_another_language_is_text_with_its_fences
    { "~~~text\n```cpp\nno\n```\n~~~\n" => [], "````markdown\n```cpp\nno\n```\n````\n" => [],
      "```\n~~~cpp\nno\n~~~\n```\n" => [], "~~~\n```cpp\nno\n```\n~~~\n```cpp\nint a;\n```\n" => ["int a;\n"],
      "```cpp\nint a;\n```\n~~~ text\n```c++\nno\n```\n~~~\n~~~cpp\nint b;\n~~~\n" => ["int a;\n", "int b;\n"],
      "``` a`b\n```cpp\nint a;\n```\n" => ["int a;\n"], "~~~ a`b\n```cpp\nno\n```\n~~~\n" => [] }.each do |text, code|
      assert_equal code, GuideExamples.examples('README.md', text).map(&:code), text
    end
    header = "/**\n *  @code{.sh}\n *  echo no(\n *  @endcode\n *  @code{.cpp}\n *  int a;\n *  @endcode\n */\n"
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
      /** A comment with no stars.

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
  # first line of an item of a list, its mark is a margin, also before a
  # quote that begins there. A mark with no space after it is text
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
      "  > ```cpp\n   >  int a;\n  > ```\n" => [" int a;\n"],
      "- > ```cpp\n  > int a;\n  > ```\n\ntext\n" => ["int a;\n"],
      "1. > ```cpp\n   > int a;\n   > ```\n" => ["int a;\n"],
      "1) > ```cpp\n   > int a;\n   > ```\n" => ["int a;\n"],
      "> - > ```cpp\n>   > int a;\n>   > ```\n" => ["int a;\n"],
      "- > - ```cpp\n  >   int a;\n  >   ```\n" => ["int a;\n"],
      "- > text\n  > ```cpp\n  > int a;\n  > ```\n" => ["int a;\n"],
      "    - > ```cpp\n      > int a;\n      > ```\n" => [],
      "-```cpp\nint a;\n\n```cpp\nint b;\n```\n" => ["int b;\n"],
      "1.~~~cpp\nint a;\n\n~~~cpp\nint b;\n~~~\n" => ["int b;\n"] }.each do |text, code|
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

  # GitHub reads an escape or an entity in the language of a fence, as in
  # c\+\+ or c&#112;p, and the gate does not: a \ or an & in it is an
  # error, in a fence of any language, but not in a word after the language
  def test_a_backslash_or_an_ampersand_in_the_language_of_a_fence_is_an_error
    ["text\n```c\\+\\+\nint a;\n```\n", "text\n```c&#112;p\nint a;\n```\n", "text\n~~~ &amp;\nno\n~~~\n",
     "text\n```\\cpp\nint a;\n```\n"].each do |text|
      error = assert_raises(RuntimeError, text) { GuideExamples.examples('README.md', text) }
      assert_match(/\AREADME\.md:2: the language of a fence/, error.message)
    end
    assert_equal ["int a;\n"], GuideExamples.examples('README.md', "```cpp a&b\\c\nint a;\n```\n").map(&:code)
  end

  # In a header, as Doxygen reads them: \code as @code, the names of C++ in
  # braces, and the comments of lines
  def test_it_takes_the_examples_of_every_kind_of_comment_and_command
    text = "/// \\code\n/// int a;\n/// \\endcode\n//! @code{.cc}\n//!   int b;\n//! @endcode\n" \
           "/*! ```cc\n int c;\n ``` */\n/* @code{.CPP}\n   int d;\n   @endcode */\n/// @code{.py}\n/// no\n/// @endcode\n"
    assert_equal [[2, "int a;\n"], [5, "  int b;\n"], [8, "int c;\n"], [11, "  int d;\n"]],
                 places(GuideExamples.examples('a.H', text))
  end

  # The language of a command of Doxygen is in braces as Doxygen 1.9.8 takes
  # it: with a dot or not, with blanks or not, and none in {}. One that it
  # does not know, as {.c-x} or {._x}, is another language: Doxygen shows it
  # with no color. In {.c++}, {.} or {.7z}, the braces are code, and so an
  # error, as is code after them
  def test_the_language_of_a_command_of_doxygen_is_as_doxygen_takes_it
    { '{cpp}' => ["int a;\n"], ' {.cpp}' => ["int a;\n"], "{ .cpp }\t" => ["int a;\n"], '{ }' => ["int a;\n"],
      '{}' => ["int a;\n"], '{.c-x}' => [], '{._x}' => [], '{cpp-x}' => [] }.each do |braces, code|
      text = "/** @code#{braces}\n int a;\n @endcode */\n"
      assert_equal code, GuideExamples.examples('a.H', text).map(&:code), braces
    end
    ['{.c++}', '{.}', '{.7z}', '{.c\\+\\+}', '{.cpp}int a;', '{.cpp} {.cpp}', '{{.cpp}}'].each do |braces|
      text = "/** @code#{braces}\n int a;\n @endcode */\n"
      error = assert_raises(RuntimeError, braces) { GuideExamples.examples('a.H', text) }
      assert_match(/\Aa\.H:1: a @code with more in its line/, error.message)
    end
  end

  # A */ is the end of a comment that /* begins, and only there: in a comment
  # of lines, it is of the example
  def test_an_end_of_a_comment_in_a_comment_of_lines_is_code
    text = "/// @code\n/// int x = 1; /* one */\n/// @endcode\n//! @code\n//! int y = 2; /**/\n//! @endcode\n" \
           "/**\n * @code\n * int z = 3;\n * @endcode */\n"
    assert_equal ["int x = 1; /* one */\n", "int y = 2; /**/\n", "int z = 3;\n"],
                 GuideExamples.examples('a.H', text).map(&:code)
  end

  # In a guide, @code and \code are text, as GitHub shows them
  def test_a_command_of_doxygen_is_text_in_a_guide
    ["text\n@code\nno\n@endcode\n", "\\code\nno\n\\endcode\n", "- @code{.cpp}\n  no\n  @endcode\n",
     "> @code\n> no\n> @endcode\n"].each do |text|
      assert_empty GuideExamples.examples('README.md', text), text
    end
    assert_equal ["int a;\n"], GuideExamples.examples('README.md', "@code\n```cpp\nint a;\n```\n@endcode\n").map(&:code)
  end

  # Doxygen 1.9.8 takes what follows @code in its line as code, as it takes
  # a@code.org, and the gate does not read it: in a header, it is an error.
  # \@code, @codes and a @code alone in its line are not
  def test_a_command_of_doxygen_with_more_in_its_line_is_an_error
    { "/** @code int a;\n @endcode */\n" => 1, "/// \\code{.cpp} int a;\n/// \\endcode\n" => 1,
      "/** To a@code.org */\n" => 1, "/** x\\code\n int a;\n \\endcode */\n" => 1,
      "/**\n * @code\n * int a;\n * @endcode\n * A text and @code int b;\n * @endcode\n */\n" => 5
    }.each do |text, line|
      error = assert_raises(RuntimeError, text) { GuideExamples.examples('a.H', text) }
      assert_match(/\Aa\.H:#{line}: a @code with more in its line/, error.message)
    end
    assert_equal ["int a;\n"], GuideExamples.examples('a.H', "/** \\@code and @codes\n @code\n int a;\n @endcode */\n")
                                            .map(&:code)
    assert_empty GuideExamples.examples('README.md', "Text and @code int a;\n")
  end

  # A comment of HTML is not Markdown, in a guide, nor text of Doxygen, in a
  # header: what it has is skipped, as a block of another language, up to
  # the first line with -->, but for a @code or a fence in one of a header,
  # which stops the gate. One in a quote has to end in it: GitHub hides all
  # that follows one that does not. A <!-- after the mark of a list with no
  # space after it is text
  def test_a_comment_of_html_is_skipped
    { "<!--\n```cpp\nno\n```\n-->\n```cpp\nint a;\n```\n" => ["int a;\n"],
      "<!-- -->\n```cpp\nint a;\n```\n" => ["int a;\n"], "<!-->\n```cpp\nint a;\n```\n" => ["int a;\n"],
      "<!--\nno --> text\n```cpp\nint a;\n```\n" => ["int a;\n"],
      "> <!--\n> ```cpp\n> no\n> ```\n> -->\n" => [], "> <!-- -->\n\n```cpp\nint a;\n```\n" => ["int a;\n"],
      "- <!--\n  ```cpp\n  no\n  ```\n  -->\n" => [], "- > <!--\n  > ```cpp\n  > no\n  > ```\n  > -->\n" => [],
      "```cpp\n<!--\nint a;\n```\n" => ["<!--\nint a;\n"],
      "Text <!--\n```cpp\nint a;\n```\n-->\n" => ["int a;\n"], "  <!--\n```cpp\nno\n```\n-->\n" => [],
      "-<!--\n```cpp\nint a;\n```\n" => ["int a;\n"]
    }.each do |text, code|
      assert_equal code, GuideExamples.examples('README.md', text).map(&:code), text
    end
    ["/** <!--\n int a(;\n -->\n @code\n int b;\n @endcode */\n",
     "/** <!-- int a(; -->\n @code\n int b;\n @endcode */\n"].each do |text|
      assert_equal ["int b;\n"], GuideExamples.examples('a.H', text).map(&:code), text
    end
    assert_equal [[8, 'g']], GuideExamples.table_names('README.md', "<!--\n#{HEAD}| `a.H` | `f()` | A |\n-->\n#{HEAD}" \
                                                                    "| `b.H` | `g()` | B |\n")
                                          .map { |_, line, _, name| [line, name] }
    comment = /\AREADME\.md:2: a comment of HTML that does not end/
    { "text\n<!--\n```cpp\nno\n```\n" => comment,
      "text\n> <!--\n> ```cpp\n> no\n\n```cpp\nint a;\n```\n-->\n" => comment,
      "text\n- > <!--\n  > no\n  text -->\n" => comment,
      "text\n```cpp\nint a;\n" => /\AREADME\.md:2: a block of code that does not end/ }.each do |text, message|
      assert_match message, assert_raises(RuntimeError, text) { GuideExamples.examples('README.md', text) }.message
    end
  end

  # In a header, only its comments are read, and a @code, a \code or a fence
  # out of them is an error: in code or in a literal, also in a line with a
  # comment that the gate reads, or in a comment that the gate does not see
  # as the compilers and Doxygen do, below a raw string whose delimiter has
  # a " or an #include with a // in its brackets, where the gate passed a
  # header whose example Doxygen shows, without checking it. A @endcode, a
  # \\code, or a mark in a comment, is not one, and a literal is no comment,
  # as one with a <!--, which would hide the example below it (Codex, round
  # 11). One out of them below another in them is one too (Codex, round 12)
  def test_a_mark_out_of_the_comments_of_a_header_is_an_error
    fault = 'a @code or a fence out of the comments that the gate reads: in code or in a literal, or in a ' \
            'comment that the gate does not see as the compilers do'
    { "auto s = R\"(\n```cpp\nno;\n```\n)\";\n/** @code\n int a;\n @endcode */\n" => 2,
      "/// A\nauto s = \"@code\"; // b\n" => 2, "#define D \\code\n" => 1, "/* a */ auto s = \"~~~\";\n" => 1,
      "const char *s = R\"\"(R\"y()\"\";\n/** @code\nint bad(;\n@endcode */\nauto t = \")y\";\n" => 2,
      "#include <sys//types.h> /**\n@code\nint bad(;\n@endcode */\n" => 2,
      "const char *s = R\"\"(R\"y()\"\";\n/** @code \")y\"; // t\nint bad(;\n@endcode */\n" => 2,
      "/** @code\n int a;\n @endcode */\nauto s = \"@code\";\n" => 4 }.each do |text, line|
      error = assert_raises(GuideExamples::Malformed, text) { GuideExamples.examples('a.H', text) }
      assert_equal "a.H:#{line}: #{fault}", error.message, text
    end
    { "/** @code\n int a;\n @endcode */\nauto s = \"@endcode \\\\code\";\n" => [[2, "int a;\n"]],
      "/// ```cpp\n/// int b;\n/// ```\n" => [[2, "int b;\n"]],
      "auto s = R\"(\n<!--\n)\";\n/** @code\n int c;\n @endcode */\n" => [[5, "int c;\n"]] }.each do |text, found|
      assert_equal found, places(GuideExamples.examples('a.H', text)), text
    end
  end

  # A block of code of a header has to end in the comment where it begins:
  # Doxygen 1.9.8 shows in another way one that goes on past a line with
  # code, also before a comment, past a // in a block of ///, or in another
  # /* comment, where the gate read it without those lines, and one that a
  # // or a /* comment, which Doxygen does not read, opens above a comment
  # of Doxygen, whose example the gate did not read (Codex, round 12). The
  # lines /// and //! of a block, each alone in
  # its line, are one comment, also with blank lines between them, which
  # are empty lines of the block, as Doxygen shows them: a raw string over
  # one of them compiled without it (Codex, round 13), and stops the gate
  # now, as a raw string of more than one line (Codex, round 14); a //// is
  # a ///, and so are the // of a block in // comments, which Doxygen does
  # not show. Each case with /// or /* is as Doxygen shows it
  def test_a_block_of_a_header_ends_in_the_comment_where_it_begins
    fault = 'a block of code that does not end in the comment where it begins, which Doxygen reads in another way'
    doc = "/** @file\n * @code\n * int f() { return nope; }\n * @endcode\n */\n"
    { "/// @file\n/// @code\n/// int f() {\nint x;\n/// }\n/// @endcode\nint y;\n" => 5,
      "/// @file\n/// @code\n/// int f() {\nint x; /// int y;\n/// }\n/// @endcode\nint z;\n" => 4,
      "/// @file\n/// @code\n/// int f() {\n// int x;\n/// }\n/// @endcode\nint y;\n" => 4,
      "/** @file\n @code\n int f() {\n */\nint x;\n/** }\n @endcode */\nint z;\n" => 6,
      "/** @file\n @code\n int f() {\n */\n\n/** }\n @endcode */\nint z;\n" => 6,
      "/// @file\n/// @code\n/// int f() {\n/** }\n @endcode */\nint z;\n" => 4,
      "// ~~~~~~~~\nint before;\n#{doc}// ~~~~~~~~\n" => 3,
      "/* ~~~text */\nint before;\n#{doc}/* ~~~ */\n" => 3 }.each do |text, line|
      error = assert_raises(GuideExamples::Malformed, text) { GuideExamples.examples('a.H', text) }
      assert_equal "a.H:#{line}: #{fault}", error.message, text
    end
    { "/// @file\n/// @code\n/// int f() {\n\n/// }\n/// @endcode\nint y;\n" => [[3, "int f() {\n\n}\n"]],
      "/// @file\n/// @code\n/// int f() {\n\n\n/// }\n/// @endcode\nint y;\n" => [[3, "int f() {\n\n\n}\n"]],
      "/// @code\n/// int a;\n  \t\n/// int b;\n/// @endcode\n" => [[2, "int a;\n\nint b;\n"]],
      "/// @file\n/// @code\n/// int f() {\n//! int x;\n/// }\n/// @endcode\nint y;\n" =>
        [[3, "int f() {\nint x;\n}\n"]],
      "/// @file\n/// @code\n/// int f() {\n//// int x;\n/// }\n/// @endcode\nint y;\n" =>
        [[3, "int f() {\n/ int x;\n}\n"]],
      "/// @file\n/// @code\n/// int f() {\n/// }\n/// @endcode\nint y;\n" => [[3, "int f() {\n}\n"]],
      "/** @file\n @code\n int f() {\n }\n @endcode */\nint y;\n" => [[3, "int f() {\n}\n"]],
      "/// @file\n  /// @code\n  /// int f() {\n  /// }\n  /// @endcode\nint y;\n" => [[3, "int f() {\n}\n"]],
      "// @code\n// int f() {\n\n// }\n// @endcode\nint y;\n" => [[2, "int f() {\n\n}\n"]] }.each do |text, found|
      assert_equal found, places(GuideExamples.examples('a.H', text)), text
    end
  end

  # A block of code of a header, or a comment of HTML, in a quote is an
  # error, also in one of an item of a list, as is one below a line of a
  # quote with no blank line between them. Doxygen 1.9.8 takes the last > of
  # a line for that of a quote only before a blank, and shows >int a; for the
  # code of >@code, and that of - > @code, where the gate compiled the lines
  # without their > (Codex, round 15); it does not end a block with its
  # quote (Codex, round 13), takes a > more in a line of one for a deeper
  # quote (Codex, round 14), and shows the tag that ends a quote in the code
  # of a block just below it. Below a blank line, and in a line of a block, a
  # > is not one, as in a guide, where GitHub shows the blocks of quotes
  def test_a_block_of_a_header_in_a_quote_or_just_below_one_is_an_error
    fault = 'a block of code or a comment of HTML in a quote, or below one with no blank line between them, which ' \
            'Doxygen shows in another way'
    { "/// >@code\n/// >int a;\n/// >@endcode\n" => 1, "/// text\n/// > @code\n/// > int a;\n/// > @endcode\n" => 2,
      "/// > >\\code\n/// > >int a;\n/// > >\\endcode\n" => 1, "/** - > @code\n *   > int a;\n *   > @endcode */\n" => 1,
      "/// > ```cpp\n/// > int a;\n/// > ```\n" => 1, "///     > ~~~\n///     > int a;\n///     > ~~~\n" => 1,
      "/// > <!--\n/// > a\n/// > -->\n" => 1, "///\t> <!-- a -->\n" => 1, "/// > a@code.org\n" => 1,
      "/// > a\n/// @code\n/// int a;\n/// @endcode\n" => 2, "/// > a\n/// b\n///   ```cpp\n/// int a;\n/// ```\n" => 3,
      "/// 1. >a\n/// <!-- b -->\n" => 2 }.each do |text, line|
      error = assert_raises(GuideExamples::Malformed, text) { GuideExamples.examples('a.H', text) }
      assert_equal "a.H:#{line}: #{fault}", error.message, text
    end
    { "/// > a\n///  \n/// @code\n/// int a;\n/// @endcode\n" => [[4, "int a;\n"]],
      "/// > a\n\n/// ```cpp\n/// int a;\n/// ```\n" => [[4, "int a;\n"]],
      "/// a > b\n/// @code\n/// > b;\n/// @endcode\n/// @code\n/// int c;\n/// @endcode\n" =>
        [[3, "> b;\n"], [6, "int c;\n"]],
      "/// > a\n/// > b\n" => [] }.each do |text, found|
      assert_equal found, places(GuideExamples.examples('a.H', text)), text
    end
    { "> ```cpp\n> int a;\ntext\n" => "int a;\n", "> ```cpp\n> int a;\n> > b;\n> ```\n" => "int a;\n> b;\n",
      "> a\n```cpp\nint a;\n```\n" => "int a;\n" }.each do |text, code|
      assert_equal [code], GuideExamples.examples('README.md', text).map(&:code), text
    end
  end

  # A fence of a header out of a block is alone in its line, with up to
  # three spaces before it and the letters of its language, or none, after
  # it. Doxygen 1.9.8 shows as code what follows the letters, as the ++ of
  # ```c++ or all of ``` cpp, it reads the language of ```{.cpp}, which the
  # gate skipped (Codex, round 15), and it does not see a fence after the
  # mark of an item of a list or after text, whose end begins then a block
  # with the text below it: each is an error, also of another language. In a
  # guide, GitHub shows the blocks of C++ of these
  def test_a_fence_of_a_header_is_alone_in_its_line_with_its_language
    fault = 'a fence that is not alone in its line with the letters of its language, or with none, which Doxygen ' \
            'reads in another way'
    ['```c++', '``` cpp', "```\tcpp", '```cpp extra', '```cpp{1}', '```cpp2', '```cpp-x', '```{.cpp}', '~~~ {.cpp}', '```{}',
     '```{.}', '```.cpp', '``` a`b', '~~~.sh', '- ```cpp', '* ~~~', '1. ```text', '- - ```cpp', 'text ```cpp', '<b>~~~',
     '   ```cpp', '    ```cpp', "\t~~~", '# ```', 'Use ```int a;``` here'].each do |line|
      text = "/**\n * text\n * #{line}\n * int a;\n * ```\n * ~~~\n */\n"
      error = assert_raises(GuideExamples::Malformed, line) { GuideExamples.examples('a.H', text) }
      assert_equal "a.H:3: #{fault}", error.message, line
    end
    { '```cpp' => ["int a;\n"], '  ```cxx' => ["int a;\n"], "```CC \t" => ["int a;\n"], '```text' => [],
      '```c' => [], "Use `` a `b` ``\n * ```cpp" => ["int a;\n"] }.each do |line, code|
      text = "/**\n * text\n * #{line}\n * int a;\n * ```\n */\n"
      assert_equal code, GuideExamples.examples('a.H', text).map(&:code), line
    end
    { "``` cpp\nint a;\n```\n" => ["int a;\n"], "- ```c++\n  int a;\n  ```\n" => ["int a;\n"],
      "```cpp{1}\nno\n```\n" => [], "text ```cpp\nint a;\n" => [] }.each do |text, code|
      assert_equal code, GuideExamples.examples('README.md', text).map(&:code), text
    end
  end

  # Doxygen 1.9.8 shows a fence of no language in a header as it shows a
  # @code of none, with the language of the header: the gate compiles both,
  # where it skipped the fence (Codex, round 15). In a guide, it is text, as
  # on GitHub
  def test_a_fence_of_no_language_of_a_header_is_of_cpp
    ["/// text\n/// ```\n/// int a;\n/// ```\n", "/**\n * text\n *   ~~~~  \n *   int a;\n *   ~~~~\n */\n",
     "/// text\n/// @code\n/// int a;\n/// @endcode\n"].each do |text|
      assert_equal ["int a;\n"], GuideExamples.examples('a.H', text).map(&:code), text
    end
    text = "/// text\n/// ```\n/// #line 7\n/// ```\n"
    assert_match(/\Aa\.H:3: a #line/, assert_raises(GuideExamples::Malformed) { GuideExamples.examples('a.H', text) }.message)
    assert_empty GuideExamples.examples('README.md', "```\nno(\n```\n~~~ \nno(\n~~~\n")
  end

  # Doxygen 1.9.8 shows a */ in a fence of a comment of lines as *&zwj;/,
  # which does not compile (round 16): one in a block of C++ of a fence of a
  # header is an error. That of a @code, of a fence of another language or of
  # a guide is not
  def test_the_end_of_a_comment_in_a_fence_of_a_header_is_an_error
    fault = 'a */ in a fence of a comment of lines, which Doxygen shows with more in it: a @code may have it'
    { "/// ```cpp\n/// int a;\n/// f(/* b */ 1);\n/// ```\n" => 3, "//! ~~~\n//! */\n//! ~~~\n" => 2 }.each do |text, line|
      error = assert_raises(GuideExamples::Malformed, text) { GuideExamples.examples('a.H', text) }
      assert_equal "a.H:#{line}: #{fault}", error.message, text
    end
    { "/// @code\n/// f(/* b */ 1);\n/// @endcode\n" => ["f(/* b */ 1);\n"], "/// ```text\n/// a */\n/// ```\n" => [],
      "/** ```cpp\n int a;\n ``` */\n" => ["int a;\n"] }.each do |text, code|
      assert_equal code, GuideExamples.examples('a.H', text).map(&:code), text
    end
    assert_equal ["f(/* b */ 1);\n"], GuideExamples.examples('README.md', "```cpp\nf(/* b */ 1);\n```\n").map(&:code)
  end

  # So does a comment of HTML of a header, which Doxygen 1.9.8 ends with its
  # comment: one that a // or a /* comment, which Doxygen does not read,
  # opens above a comment of Doxygen, or that a comment of Doxygen opens
  # above another one, hid the example of the comment between them, which
  # Doxygen shows. One in the lines /// of a comment ends in any of them,
  # also past a blank line (Codex, round 12), but one that a /// after code
  # opens ends in its line, and Doxygen shows the example below it
  def test_a_comment_of_html_of_a_header_ends_in_the_comment_where_it_begins
    fault = 'a comment of HTML that does not end in the comment where it begins, which Doxygen reads in another way'
    doc = "/** @file\n * @code\n * int f() { return nope; }\n * @endcode\n */\n"
    { "// <!--\nint before;\n#{doc}// -->\n" => 3, "/* <!-- */\nint before;\n#{doc}/* --> */\n" => 3,
      "/// <!--\nint before;\n#{doc}/// -->\nint after;\n" => 3,
      "/** <!-- */\nint before;\n/** --> */\n" => 3,
      "int a; /// <!--\n/// @code\n/// no(\n/// @endcode\n/// -->\n" => 2 }.each do |text, line|
      error = assert_raises(GuideExamples::Malformed, text) { GuideExamples.examples('a.H', text) }
      assert_equal "a.H:#{line}: #{fault}", error.message, text
    end
    text = "/// <!--\n/// int a(;\n\n/// -->\n/// @code\n/// int b;\n/// @endcode\n"
    assert_equal [[6, "int b;\n"]], places(GuideExamples.examples('a.H', text))
  end

  # Doxygen 1.9.8 reads no Markdown in a <pre> of a header, nor Markdown or
  # HTML in a @verbatim, a \verbatim, a @latexonly or a @dot: a fence with a
  # /* or a <!-- there opened, for the gate only, a block or a comment that
  # hid a @code below it, which Doxygen shows (round 15). A @code, a \code or
  # a fence of a header in a comment of HTML, also in the line that begins
  # it or in the one that ends it, or in a line of a block but for the one
  # that ends it, also a longer fence, which Doxygen does not take for its
  # end (round 16), a ~~~ of code or a @code after code, also in a /**
  # comment, is an error. The line that ends a block,
  # also with \endcode for a @code, and a <!-- in a block, are not, as a
  # fence or a @code in a block or in a comment of a guide, which GitHub
  # reads as the gate
  def test_a_mark_in_a_block_or_in_a_comment_of_html_of_a_header_is_an_error
    fault = 'a @code, a \\code or a fence in a block or in a comment of HTML, which Doxygen may read as one, as in a ' \
            '<pre> or a @verbatim'
    { "/// <pre>\n/// ```cpp\n/// /*\n/// @code\n/// int broken(;\n/// @endcode\n/// */\n/// ```\n/// </pre>\n" => 4,
      "/// @verbatim\n/// <!--\n/// @endverbatim\n/// @code\n/// int broken(;\n/// @endcode\n/// -->\n" => 4,
      "/// \\verbatim\n/// <!--\n/// \\endverbatim\n/// \\code\n/// int broken(;\n/// \\endcode\n/// -->\n" => 4,
      "/// @code{.sh}\n/// ```cpp\n/// ```\n/// @endcode\n" => 2, "/// ```cpp\n/// int a = ~~~0;\n/// ```\n" => 2,
      "/// @code\n/// int a; // @code\n/// @endcode\n" => 2, "/// ```cpp\n/// \\code\n/// ```\n" => 2,
      "/// ````cpp\n/// ```\n/// ````\n" => 2, "/// ```cpp\n/// int a;\n/// ````\n/// ```\n" => 3,
      "/// ~~~text\n/// a\n///  ~~~~~\n/// ~~~\n" => 3,
      "/** <!--\n @code\n int a;\n @endcode\n -->\n @code\n int b;\n @endcode */\n" => 2,
      "/** <!-- @code -->\n @code\n int b;\n @endcode */\n" => 1, "/// <!-- ~~~\n/// -->\n" => 1,
      "/// <!--\n/// a @code -->\n" => 2 }.each do |text, line|
      error = assert_raises(GuideExamples::Malformed, text) { GuideExamples.examples('a.H', text) }
      assert_equal "a.H:#{line}: #{fault}", error.message, text
    end
    { "/// text\n/// ```cpp\n/// int a;\n/// ```\n" => [[3, "int a;\n"]],
      "/// @code\n/// int a;\n/// \\endcode\n" => [[2, "int a;\n"]],
      "/// @code{.sh}\n/// <!--\n/// @endcode\n/// @code\n/// int b;\n/// @endcode\n/// -->\n" => [[5, "int b;\n"]],
      "/// <!--\n/// int a(;\n/// -->\n/// @code\n/// int b;\n/// @endcode\n" => [[5, "int b;\n"]] }.each do |text, found|
      assert_equal found, places(GuideExamples.examples('a.H', text)), text
    end
    { "~~~text\n```cpp\n@code\n```\n~~~\n```cpp\n// @code\nint a;\n```\n" => ["// @code\nint a;\n"],
      "<!-- ``` -->\n```cpp\nint a;\n```\n" => ["int a;\n"], "<!--\n``` -->\n```cpp\nint a;\n```\n" => ["int a;\n"] }
      .each do |text, code|
      assert_equal code, GuideExamples.examples('README.md', text).map(&:code), text
    end
  end

  # A comment of HTML of a header has to be alone in its lines: Doxygen
  # 1.9.8 shows a @code after the --> that ends one, in its line, which the
  # gate skipped with the line, and hides up to the next --> what follows a
  # <!-- after text, and <!--> or <!--->, which the gate read (Codex, round
  # 14). One that begins after text, or whose first --> has more after it,
  # in its first line or in its last one, is an error, as are <!--> and
  # <!--->, out of a block. One with blanks after its -->,
  # <!---->, and one after the mark of an item of a list, are not, as a <!--
  # in a block, or in a guide, where GitHub ends one in another way
  def test_a_comment_of_html_of_a_header_is_alone_in_its_lines
    fault = 'a comment of HTML that is not alone in its lines, or that begins with <!--> or <!--->, which Doxygen ' \
            'reads in another way'
    { "/// <!-- a --> @code\n/// int b;\n/// @endcode\n" => 1, "/// <!--\n/// a --> \\code\n/// int b;\n/// \\endcode\n" => 2,
      "/** <!--\n * a --> @code\n * int b;\n * @endcode */\n" => 2, "/// text <!--\n/// @code\n/// no(\n/// @endcode\n" => 1,
      "/// <!-->\n/// @code\n/// int a;\n/// @endcode\n/// -->\n" => 1, "/// <!--->\n/// -->\n" => 1,
      "/// <!-- a --> b <!-- c\n" => 1, "/// - text <!-- a -->\n" => 1, "/** <!-- a --> x */\n" => 1,
      "/// <!--\n/// a --> b\n/// -->\n" => 2,
      "/// <!-- a --> b -->\n" => 1, "/// <!--\n/// a --> b -->\n" => 2 }.each do |text, line|
      error = assert_raises(GuideExamples::Malformed, text) { GuideExamples.examples('a.H', text) }
      assert_equal "a.H:#{line}: #{fault}", error.message, text
    end
    { "/// <!-- a -->  \t\n/// @code\n/// int b;\n/// @endcode\n" => [[3, "int b;\n"]],
      "/// <!--\n/// a -->  \n/// @code\n/// int b;\n/// @endcode\n" => [[4, "int b;\n"]],
      "/// <!---->\n/// @code\n/// int b;\n/// @endcode\n" => [[3, "int b;\n"]],
      "/// - <!-- a -->\n/// @code\n/// int b;\n/// @endcode\n" => [[3, "int b;\n"]],
      "/// @code\n/// auto s = \"a <!-- b --> c\";\n/// @endcode\n" => [[2, "auto s = \"a <!-- b --> c\";\n"]],
      "/// <!--\n/// a <!-- b\n/// -->\n/// @code\n/// int b;\n/// @endcode\n" => [[5, "int b;\n"]] }.each do |text, found|
      assert_equal found, places(GuideExamples.examples('a.H', text)), text
    end
    assert_equal ["int a;\n"], GuideExamples.examples('README.md', "Text <!-- a --> b\n<!-- c --> d\n```cpp\nint a;\n```\n")
                                            .map(&:code)
  end

  # A line of a block with a #line, or with a mark of a line, as # 1, also
  # with %: for the #, is an error, also in a header: the gate numbers the
  # lines of the ways of a block with a #line of its own, which overrode
  # it, so that a branch of an #if on __LINE__ changed, and a program
  # without the } of its main passed (Codex, round 12). So is one with
  # comments as blanks, which the compilers take as a #line, and the gate
  # did not (Codex, round 13): of one line, as #/**/line 1, or the end of
  # one that begins above it, as */ #line 1, and so is a # that a comment
  # that goes on in the next line follows, which may hide one. All before a
  # */ may be a comment that begins above it, as the text before a /* that
  # ends there, which the compilers take then as a #line (Codex, round 14):
  # a #line after a */ is one, also in a literal or after a //, where it is
  # text. A comment after the # ends at its first */, also with another
  # after the line, as # /* a */ line 7 /* b */. One in a block of another
  # language, in a comment, or with code before its # and no */, is not one
  def test_a_line_directive_in_a_block_is_an_error
    fault = 'a #line, or a mark of a line as # 1, which the #line of the gate would override, ' \
            'or a # whose comment may hide one'
    { "```cpp\n#line 100\nint a;\n```\n" => 'README.md:2',
      "```cpp\nint a;\n #  line 7 \"x.cc\"\n```\n" => 'README.md:3',
      "```cpp\n# 100 \"x.cc\"\n```\n" => 'README.md:2', "```cpp\n%:line 5\n```\n" => 'README.md:2',
      "```cpp\n#1\n```\n" => 'README.md:2', "/** @code\n #line 3\n @endcode */\n" => 'a.H:2',
      "```cpp\n#/**/line 100\n```\n" => 'README.md:2', "```cpp\n/* a */ #line 7\n```\n" => 'README.md:2',
      "```cpp\n/**/ %: /**/ line 5\n```\n" => 'README.md:2', "```cpp\n# /***/ 100 \"x.cc\"\n```\n" => 'README.md:2',
      "/// @code\n/// #/* a */1\n/// @endcode\n" => 'a.H:2', "```cpp\n/* a\n*/ #line 700\n```\n" => 'README.md:3',
      "```cpp\n/* a\nb*/%:line 700\n```\n" => 'README.md:3', "```cpp\n#/*\n*/line 700\n```\n" => 'README.md:2',
      "```cpp\n# /* a */ /* b\nc */ 700\n```\n" => 'README.md:2', "```cpp\n%: /*\n*/ define X\n```\n" => 'README.md:2',
      "```cpp\n# /* a note\n*/ if 0\n```\n" => 'README.md:2',
      "/// @code\n/// /* a\n///  */ # 7\n/// @endcode\n" => 'a.H:3',
      "```cpp\n/* a\nb /* c */ #line 700\n```\n" => 'README.md:3', "/// @code\n/// /* a\n/// b /* c */ %: 7\n" \
                                                                    "/// @endcode\n" => 'a.H:3',
      "```cpp\nint b; /**/ #line 5\n```\n" => 'README.md:2', "```cpp\n/*/ #line 4 */\n```\n" => 'README.md:2',
      "```cpp\nint c; /* d\n*/ int e; /* f */ #line 7\n```\n" => 'README.md:3',
      "```cpp\nauto s = \"*/ #line 7\";\n```\n" => 'README.md:2',
      "```cpp\nint a; // b */ #line 100\n```\n" => 'README.md:2',
      "```cpp\n# /* a */ line 7 /* b */\n```\n" => 'README.md:2',
      "/// @code\n/// %:/**/7/**/\n/// @endcode\n" => 'a.H:2' }.each do |text, place|
      file = place[/\A[^:]+/]
      error = assert_raises(GuideExamples::Malformed, text) { GuideExamples.examples(file, text) }
      assert_equal "#{place}: #{fault}", error.message, text
    end
    code = "#include <a.H>\nint line = 1; // #line 2\n#define LINE\n#linex\n/* #line 3 */\nint b; #line 5\n" \
           "/* a\n * #line 6\n */\nint c; /* d\n*/ int e;\n# /**/ define F\n#define G /*\n*/ 1\n"
    assert_equal [[5, code]], places(GuideExamples.examples('README.md', "```text\n#line 1\n```\n```cpp\n#{code}```\n"))
  end

  # A reader may have the lines of a block with other blanks before them than
  # the gate: GitHub takes a tab before a line as up to four spaces, and
  # Doxygen 1.9.8 keeps the blanks of a line of a block past those of the
  # line with the fewest, which changed what a raw string over two lines of
  # a header has (Codex, round 14). A line of a block with a raw string that
  # does not end in it is an error, in a guide and in a header, also over a
  # blank line, with each prefix, with a delimiter of 16 characters or with
  # a " in it, with its ) and its delimiter in it but no " after them,
  # after one that ends, and in a comment. One that ends in its line is
  # not, nor an R" that begins none, nor one in a block of another language
  # or out of a block
  def test_a_raw_string_that_does_not_end_in_its_line_is_an_error
    fault = 'a raw string that does not end in its line, whose lines a reader may have with other blanks'
    { "```cpp\nauto s = R\"(a\nb)\";\n```\n" => 'README.md:2', "  ```cpp\n  auto s = R\"(a\n\tb)\";\n  ```\n" => 'README.md:2',
      "/// @code\n/// auto s = R\"(a\n///     b)\";\n/// @endcode\n" => 'a.H:2',
      "/// @code\n/// auto s = R\"(a\n  \t\n/// b)\";\n/// @endcode\n" => 'a.H:2',
      "```cpp\nint a;\nauto s = u8R\"x(a)x\" LR\"y(b\n)y\";\n```\n" => 'README.md:3',
      "```cpp\nauto s = UR\"0123456789abcdef(a\n)0123456789abcdef\";\n```\n" => 'README.md:2',
      "```cpp\nauto s = uR\"\"(a\n)\"\";\n```\n" => 'README.md:2', "```cpp\n// R\"(\n```\n" => 'README.md:2',
      "```cpp\nauto s = R\"x(a)\";\n)x\";\n```\n" => 'README.md:2', "```cpp\nauto s = u8R\"(a\n)\";\n```\n" => 'README.md:2',
      "```cpp\nauto s = R\"x(a)xb\n)x\";\n```\n" => 'README.md:2' }.each do |text, place|
      file = place[/\A[^:]+/]
      error = assert_raises(GuideExamples::Malformed, text) { GuideExamples.examples(file, text) }
      assert_equal "#{place}: #{fault}", error.message, text
    end
    { "```cpp\nauto s = R\"(a)\" R\"x(b)x\" u8R\"(c)\";\n```\n" => ["auto s = R\"(a)\" R\"x(b)x\" u8R\"(c)\";\n"],
      "```cpp\nauto s = FOOR\"(\";\n```\n" => ["auto s = FOOR\"(\";\n"], "```text\nR\"(a\n```\n" => [],
      "```cpp\nauto s = R\"x(a)x\" \")x\";\n```\n" => ["auto s = R\"x(a)x\" \")x\";\n"] }.each do |text, code|
      assert_equal code, GuideExamples.examples('README.md', text).map(&:code), text
    end
    assert_equal ["int a;\n"], GuideExamples.examples('a.H', "/// R\"(a\n/// @code\n/// int a;\n/// @endcode\n").map(&:code)
  end

  # With a declaration that names the main of the program, in the line where
  # the block begins, below the end of a macro main
  def test_a_block_with_a_main_is_a_program_as_it_is
    ["#include <a.H>\nint main () {}\n", "#include <a.H>\n\n  int\nmain(int argc, char ** argv) {}\n",
     "auto main() -> int {}\n", "// /*\nint main()\n{\n}\n// */\n", "auto s = \"/*\";\nint main()\n{\n}\n// */\n",
     "int m = '/*';\nint main()\n{\n}\n// */\n", "/* a */ int main() /* b */ {}\n", "int/**/main() {}\n",
     "auto s = R\"(x)\";\nint main() { auto t = R\"(y)\"; }\n"].each do |code|
      assert_equal "#line 7 \"README.md\"\n#{code}\n#undef main\n" \
                   "#line 7 \"README.md\"\nnamespace __guide_entry { using ::main; }\n",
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
      struct __guide_body {};
      int main()
      {
      #line 11 "README.md"
      int domain(2);
      f();
      }
      __guide_body __guide_check;
    CPP
  end

  # What the gate puts above the main of a body, and below its }
  OPENED = "struct __guide_body {};\n"
  CLOSED = "__guide_body __guide_check;\n"

  # That the first `above` lines of the fragment `code` stay above main, and
  # the others are its body, with the lines of the guide
  def assert_above(code, above)
    lines = code.lines
    assert_equal "#line 7 \"README.md\"\n#{lines.take(above).join}#{OPENED}int main()\n{\n" \
                 "#line #{7 + above} \"README.md\"\n#{lines.drop(above).join}}\n#{CLOSED}",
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

  def test_what_only_names_main_is_the_body_of_a_function
    ["// main()\nreturn 0;\n", "// int main() comes later\nint a;\n", "domain(2);\n", "x = main();\n",
     "std::cout << \"int main()\";\n", "struct S { int main() { return 0; } };\nreturn S().main();\n",
     "auto s = \"\\\\\"; /* \" x\nint main() {}\n*/\nreturn 0;\n", "char b = '\\\\'; /* ' x\nint main() {}\n*/\nreturn 0;\n",
     "/*\nint main()\n*/\nreturn 0;\n", "auto s = R\"(\nint main()\n)\";\n",
     "auto s = u8R\"x(\n)\"\nint main()\n)x\";\n",
     "auto a = uR\"(\nint main()\n)\";\nauto b = UR\"(\nint main()\n)\";\nauto c = LR\"(\nint main()\n)\";\n"].each do |code|
      assert_equal "#line 7 \"README.md\"\n#{OPENED}int main()\n{\n#line 7 \"README.md\"\n#{code}}\n#{CLOSED}",
                   GuideExamples.program(GuideExamples::Example.new('README.md', 7, code))
    end
  end

  # A directive with the digraph %: is code for the gate, which puts it in
  # main, where an include fails, as the header of the script declares
  # (Codex, round 10)
  def test_a_directive_with_the_digraph_goes_in_main
    code = "%:include <a.H>\nf();\n"
    assert_equal "#line 7 \"README.md\"\n#{OPENED}int main()\n{\n#line 7 \"README.md\"\n#{code}}\n#{CLOSED}",
                 GuideExamples.program(GuideExamples::Example.new('README.md', 7, code))
  end

  # A program that lacks the } of its main does not pass with that of the
  # main of the way of a body, which the gate puts in a comment, a literal
  # or a branch of an #if that is not compiled, below a line that it reads
  # in another way than the compilers: a ' in a hexadecimal number with a
  # fraction, an #include with a // in its brackets, an #if with the digraph
  # %: or, with Clang, a blank out of ASCII after a #, which GCC does not
  # take. The same programs with their } pass (Codex, round 11). A comment
  # of more than one line between the # and the name of a directive, which
  # was one of them, stops the gate (Codex, round 13), as does a raw string
  # of more than one line, as one whose delimiter has a ", which was another
  # (Codex, round 14)
  def test_a_program_without_its_brace_does_not_pass_with_that_of_the_gate
    above = ["#include <cstdio>\ndouble d = 0x1.A'Bp0; /* a '\n#include <cstdlib>\n*/\n",
             "#include <cstdio>\n#include <sys//types.h> /* a note\nthat goes on */\n",
             "#include <cstdio>\n%:if 0\n#include <cstdlib>\n#endif\n"]
    broken = (above + ["#include <cstdio>\n##{[0xA0].pack('U')}if 0\n#include <cstdlib>\n#endif\n"])
             .map { |lines| "#{lines}int main() { return 0;\n" }
    starts = broken.each_index.map { |i| 4 + broken.take(i).sum { |code| code.lines.size + 3 } }
    whole = above.map { |lines| block("#{lines}int main() { return 0; }\n") }
    status, out = gate({ 'README.md' => "# Guide\n\n#{broken.map { |code| block(code) }.join("\n")}",
                         'README.es.md' => whole.join("\n") })
    assert_equal 1, status, out
    fails = out.lines(chomp: true).grep(/\A\[fail\] /)
    assert_equal starts.map { |line| "README.md:#{line}" }.sort,
                 fails.map { |line| line[/\A\[fail\] (README\.md:\d+): the example does not compile: /, 1] }.sort, out
  end

  # The } of the main of a body follows the last line of the block, as in
  # the main of a reader: an if, an else, a for, a while or a switch that
  # the block does not end does not take what the gate asks for as its
  # statement, and a #pragma GCC poison of the block takes no name of the
  # gate, as with static_assert, which the gate asked for there. A block
  # that ends main and leaves another function open passes, as it compiles
  # in the main of a reader (Codex, round 12)
  def test_the_brace_of_a_body_follows_its_last_line
    broken = ["int n = 1;\nif (n > 0)\n", "int n = 1;\nif (n > 0) n = 2;\nelse\n", "for (int i = 0; i < 2; ++i)\n",
              "int n = 0;\nwhile (n)\n", "int n = 0;\nswitch (n)\n"]
    starts = broken.each_index.map { |i| 4 + broken.take(i).sum { |code| code.lines.size + 3 } }
    good = ["#pragma GCC poison static_assert\nint n = 0;\nreturn n;\n",
            "int a = 0;\n(void)a;\n}\nint g() {\nreturn 1;\n"]
    status, out = gate({ 'README.md' => "# Guide\n\n#{broken.map { |code| block(code) }.join("\n")}",
                         'README.es.md' => good.map { |code| block(code) }.join("\n") })
    assert_equal 1, status, out
    fails = out.lines(chomp: true).grep(/\A\[fail\] /)
    assert_equal starts.map { |line| "README.md:#{line}" }.sort,
                 fails.map { |line| line[/\A\[fail\] (README\.md:\d+): the example does not compile: /, 1] }.sort, out
  end

  # A block may be a program if it names main, out of its comments and
  # literals; else it is only a body
  def test_a_block_that_does_not_name_main_has_one_way
    sizes = { "int a;\n" => 1, "domain(2);\n" => 1, "// main()\nreturn 0;\n" => 1, "auto s = \"main\";\n" => 1,
              "x = main();\n" => 2, "#define M main\nint M() {}\n" => 2, "signed main() {}\n" => 2, "int main() {}\n" => 2,
              "int n = 1'000; int main() { return n == 1000 ? 0 : 'x'; }\n" => 2,
              "auto h = 0x1'F; int main() { return 'x'; }\n" => 2,
              "double d = .5'0; int main() { return 'a' - 'a'; }\n" => 2,
              "auto c = u8'a'; int main() { return 'b'; }\n" => 2, "int n = 1'000; x = 'main';\n" => 1 }
    sizes.each do |code, size|
      assert_equal size, GuideExamples.ways(GuideExamples::Example.new('README.md', 7, code)).size, code
    end
  end

  def test_the_example_of_a_header_has_the_header
    source = GuideExamples.program(GuideExamples::Example.new('a.H', 7, "int a;\n"))
    assert source.start_with?("#include <iostream>\n#include <a.H>\nnamespace Aleph {}\nusing namespace Aleph;\n"),
           source
  end

  def test_the_same_code_in_two_guides_is_one_unit
    examples = [['README.md', 3, 'a'], ['README.es.md', 5, 'a'], ['README.es.md', 9, 'b']]
               .map { |e| GuideExamples::Example.new(*e) }
    assert_equal [%w[README.md:3 README.es.md:5], %w[README.es.md:9]],
                 GuideExamples.example_units(examples).map(&:places)
  end

  # Unless it names its place, which its #line gives to it: then it is a unit
  # in each place, as what it does may change with it (CodeRabbit, round 6),
  # and not in a longer name (Codex, round 7). One in a comment or in a
  # literal counts too: a " that bounds a raw string would hide the next
  # (Codex, round 8). The examples of a header are units in each place too
  # (Codex, round 9)
  def test_the_same_code_that_names_its_place_is_a_unit_in_each_place
    ['f(__LINE__);', 'f(__FILE__);', 'f(__FILE_NAME__);', 'f(__builtin_LINE());', 'f(__builtin_FILE());',
     'f(__builtin_FILE_NAME());', 'auto at = std::source_location::current();',
     'auto at = __builtin_source_location();', 'f(1); // __LINE__', 'f("__FILE__");',
     "auto s = R\"\"( \" )\"\"; f(__FILE__, \"a\");", "auto d = 0x1.f'fp0; f(__LINE__, 'a');"].each do |code|
      examples = [['README.md', 3], ['README.es.md', 3], ['README.md', 9]]
                 .map { |file, line| GuideExamples::Example.new(file, line, "#{code}\n") }
      units = GuideExamples.example_units(examples).map(&:places)
      assert_equal [%w[README.md:3], %w[README.es.md:3], %w[README.md:9]], units, code
    end
    examples = [['a.H', 5], ['a.H', 9]].map { |file, line| GuideExamples::Example.new(file, line, "f(__LINE__);\n") }
    assert_equal [%w[a.H:5], %w[a.H:9]], GuideExamples.example_units(examples).map(&:places)
    ["int source_location_count = 1;\n", "int my__LINE__ = 1;\n", "f(__builtin_LINE_x());\n"].each do |code|
      examples = [['README.md', 3], ['README.es.md', 3]]
                 .map { |file, line| GuideExamples::Example.new(file, line, code) }
      assert_equal [%w[README.md:3 README.es.md:3]], GuideExamples.example_units(examples).map(&:places), code
    end
    code = "static_assert(__LINE__ == 4);\n"
    status, out = gate({ 'README.md' => "# Guide\n\n#{block(code)}", 'README.es.md' => block(code) })
    assert_equal 1, status, out
    assert_match(/\Aguides: 2 examples, 2 different, /, out)
    assert_match(/^\[fail\] README\.es\.md:2: the example does not compile: README\.es\.md:2:\d+: error: /, out)
    assert_equal 1, out.scan('[fail]').size, out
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
      '-DBUILD' => nil, '' => nil, '::Aleph::Generator<T>' => 'Generator', '::twice()' => 'twice',
      '::CA::Lattice' => 'CA::Lattice', '::Outside' => 'Outside', '::' => nil, ':::a' => nil,
      'twice (1)' => 'twice', 'Gen_Polynomial <C>' => 'Gen_Polynomial', ' find_bridges() ' => 'find_bridges',
      'Aleph::Generator <T>' => 'Generator', ' ' => nil, 'a b ()' => nil }.each do |text, name|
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

  # A cell of headers may have links of every kind, and more than one
  # header, apart by commas, slashes or words, also by a comma and a word
  # (Codex, round 11), with a blank after the word; a cell with other text
  # is not one. Its spans of code,
  # and those of the names, are as GitHub shows them. A header may have the
  # ++ of C++ and dots in its name, and be one of C, as c-api.h (Codex,
  # round 10)
  def test_a_cell_of_headers_may_have_links_and_more_than_one
    text = <<~MD
      | Headers | Names |
      |---|---|
      | [`a.H`](a.H) | `f()` |
      | `a.H`, `b.H` | `g()` |
      | `a.H` / [`b.H`](docs/b.md#b) or `c.H` | `h()` |
      | `a.H` `b.H` y `c.H` & `d.H` | `i()` |
      | `a.H` gives | `no()` |
      | [`a.H`](a.H) and more | `no()` |
      | [the `a.H`](a.H) | `no()` |
      | see `a.H` | `no()` |
      | [`a.H`][a] | `j()` |
      | [`a.H`][] / [`b.H`] | `k()` |
      | [`a.H`] more | `no()` |
      | `` a.H `` | `` l() `` |
      | ``a.H`` and ```b.H``` | `m()`, ``n`` |
      | `a++.H` | `o()` |
      | `v2.a.H` | `p()` |
      | `c-api.h` | `q()` |
      | `a.H`, and `b.H` | `r()` |
      | `a.H`, `b.H`, or `c.H` | `s()` |
      | `a.H` , y `b.H`, o [`c.H`](c.H) | `t()` |
      | `a.H`, plus `b.H` | `no()` |
      | `a.H` and`b.H` | `no()` |
      | `a.H`, and`b.H` | `no()` |

      [a]: a.H
      [`a.H`]: a.H
      [`b.H`]: b.H
    MD
    assert_equal [[3, %w[a.H], 'f'], [4, %w[a.H b.H], 'g'], [5, %w[a.H b.H c.H], 'h'], [6, %w[a.H b.H c.H d.H], 'i'],
                  [11, %w[a.H], 'j'], [12, %w[a.H b.H], 'k'], [14, %w[a.H], 'l'], [15, %w[a.H b.H], 'm'],
                  [15, %w[a.H b.H], 'n'], [16, %w[a++.H], 'o'], [17, %w[v2.a.H], 'p'], [18, %w[c-api.h], 'q'],
                  [19, %w[a.H b.H], 'r'], [20, %w[a.H b.H c.H], 's'], [21, %w[a.H b.H c.H], 't']],
                 GuideExamples.table_names('README.md', text).map { |row| row.drop(1) }
    assert_equal "#include <a.H>\n#include <b.H>\nnamespace Aleph {}\nusing namespace Aleph;\nnamespace guide\n{\n" \
                 "#line 2 \"README.md\"\nusing ::g;\n}\n",
                 GuideExamples.table_units([['README.md', 2, %w[a.H b.H], 'g']]).first.source
  end

  # A table in a block of code, of any language, is text
  def test_a_row_in_a_block_of_code_is_text
    table = ->(row) { "| H | N |\n| - | - |\n#{row}" }
    text = "```text\n#{table.("| `a.H` | `f()` |\n")}```\n#{table.("| `b.H` | `g()` |\n")}" \
           "```cpp\n#{table.("| `c.H` | `h()` |\n")}```\n> ```\n#{table.("| `d.H` | `i()` |\n").gsub(/^/, '> ')}" \
           "#{table.("| `e.H` | `j()` |\n")}"
    assert_equal [[8, %w[b.H], 'g'], [20, %w[e.H], 'j']],
                 GuideExamples.table_names('README.md', text).map { |row| row.drop(1) }
  end

  # The rows of a table are as GitHub shows them: a row with a bar, a row of
  # dashes below it with as many cells, and the rows up to a blank line, or
  # to one that begins another block. A line with a bar out of one is text.
  # A line of HTML is a row, but for one that begins a comment, below which
  # GitHub may begin another table, or a block of HTML that goes on up to
  # its end, as <?x?>, which stops the gate: GitHub shows as one a line that
  # begins with a tag that is not of a block, as <b>, which hid the rows
  # below it (Codex, round 13), and ends the table with one of a block, as
  # <p> or </div>, which goes on up to a blank line, as the rows of the
  # gate, which can only fail by them
  def test_a_line_with_a_bar_out_of_a_table_is_text
    head = "| Header | Names |\n|:--|--:|\n"
    { "Use `thrice()` | `a.H`\n" => [], "| `a.H` | `f()` |\n" => [], "| `a.H` | `f()` |\n| --- |\n" => [],
      "| `a.H` | `f()` |\n| - | - |\n" => [[1, 'f']], "| `a.H` | `f()` |\n- | -\n" => [],
      "| `a.H` | `f()` |\n-|-\n" => [[1, 'f']], "- `f()` | `a.H`\n--|--\n" => [],
      "| `a.H` | `f()` |\n-- -- | --\n" => [], "`a.H` | `f()`\n--- | ---\n" => [[1, 'f']],
      "| Header |\n---\n| `a.H` | `f()` |\n" => [], "Some text.\n`a.H` | `f()`\n---|---\n" => [[2, 'f']],
      "#{head}| `a.H` | `f()` |\n\n| `b.H` | `g()` |\n" => [[3, 'f']],
      "#{head}| `a.H` | `f()` |\n   \n| `b.H` | `g()` |\n" => [[3, 'f']],
      "#{head}plain\n| `a.H` | `f()` |\n" => [[4, 'f']],
      "#{head}| `a.H` | `f()` |\n- `g()` | `b.H`\n" => [[3, 'f']], "#{head}* `g()` | `b.H`\n" => [],
      "#{head}1. `g()` | `b.H`\n" => [], "#{head}## `g()` | `b.H`\n" => [], "#{head}<p>`g()` | `b.H`\n" => [[3, 'g']],
      "#{head}<b>x</b> | y\n| `b.H` | `g()` |\n" => [[4, 'g']],
      "#{head}<a href=\"u\">`g()`</a> | `b.H`\n" => [[3, 'g']],
      "#{head}<!-- x -->\n| `b.H` | `g()` |\n" => [],
      "<b>Header</b> | Names\n|---|---|\n| `a.H` | `f()` |\n" => [[3, 'f']],
      "#{head}```\n`g()` | `b.H`\n```\n" => [], "#{head}`g()` | `b.H`\n" => [[3, 'g']],
      "#{head}#hash `g()` | `b.H`\n" => [[3, 'g']], "#{head}---\n`g()` | `b.H`\n" => [],
      "#{head}***\n| `b.H` | `g()` |\n" => [], "#{head}_ _ _\n| `b.H` | `g()` |\n" => [],
      "#{head}-- -\n| `b.H` | `g()` |\n" => [], "#{head}--\n| `b.H` | `g()` |\n" => [[4, 'g']],
      "#{head}    `g()` | `b.H`\n" => [], "#{head}\t`g()` | `b.H`\n" => [], "#{head}  \t`g()` | `b.H`\n" => [],
      "#{head}   `g()` | `b.H`\n" => [[3, 'g']], "    | H | N |\n    |---|---|\n    | `a.H` | `f()` |\n" => [],
      "   | H | N |\n   |---|---|\n   | `a.H` | `f()` |\n" => [[3, 'f']],
      "  | H | N |\n|---|---|\n   | `a.H` | `f()` |\n" => [[3, 'f']],
      "    | H | N |\n|---|---|\n| `a.H` | `f()` |\n" => [], "\t| H | N |\n|---|---|\n| `a.H` | `f()` |\n" => [],
      "#{head}~~~ `g()` | `b.H`\n~~~\n" => [], "#{head}***`g()`*** | `b.H`\n" => [[3, 'g']],
      "#{head}-`g()` | `b.H`\n" => [[3, 'g']], "#{head}-\n| `b.H` | `g()` |\n" => [], "| `a.H` | `f()` |\n| | |\n" => [],
      "#{head}+ `g()` | `b.H`\n" => [], "#{head}2) `g()` | `b.H`\n" => [],
      "#{head}</div>\n| `b.H` | `g()` |\n" => [[4, 'g']],
      "#{head}  > `g()` | `b.H`\n" => [], "#{head}*\n| `b.H` | `g()` |\n" => [], "#{head}1.\n| `b.H` | `g()` |\n" => [],
      "#{head}#\n| `b.H` | `g()` |\n" => [], "#{head}* * *\n| `b.H` | `g()` |\n" => [],
      "#{head}- - -\n| `b.H` | `g()` |\n" => [],
      "Header\n--\n| `a.H` | `f()` |\n|---|---|\n| `b.H` | `g()` |\n" => [[3, 'f'], [5, 'g']],
      "Header\n:--\n| `a.H` | `f()` |\n|---|---|\n| `b.H` | `g()` |\n" => [],
      "Header\n-:\n| `a.H` | `f()` |\n|---|---|\n| `b.H` | `g()` |\n" => [],
      "| `a.H` | `f()` |\n:--|--:\n" => [[1, 'f']], "`a.H` | `f()`\n:--\n" => [] }.each do |text, names|
      assert_equal names, GuideExamples.table_names('README.md', text).map { |_, line, _, name| [line, name] }, text
    end
    wide = "| Header | Names |\n|---|---|\n| `b.H` | `g()` |\n"
    { '<!-- x -->' => [[6, 'g']], "<!--\nx -->" => [[7, 'g']], '<div>x</div>' => [], '<x>' => [], '<pre/>' => [],
      '<!x>' => [], '<scriptx>x' => [] }.each do |html, names|
      text = "| Names |\n|---|\n#{html}\n#{wide}"
      assert_equal names, GuideExamples.table_names('README.md', text).map { |_, line, _, name| [line, name] }, text
    end
  end

  # GitHub reads no Markdown in a block of HTML that goes on past blank
  # lines up to its end, as <pre> or <?x: a fence in it hid the block of C++
  # below it, and a table in it, the names of the one below it (Codex,
  # round 14). A line of a guide that begins one is an error, also in a
  # quote or in an item of a list, and below a row of a table, but for
  # <pre/>, <prex>, <scriptx>, <!x> and a <pre> after text, which begin
  # none. In a header, Doxygen shows a @code below a <pre>, and the gate
  # reads it
  def test_a_block_of_html_that_goes_on_to_its_end_is_an_error
    fault = 'a block of HTML that goes on past blank lines up to its end, as <pre> or <?, in which GitHub reads no ' \
            'Markdown'
    ['<pre>', '<PRE>x', '<script', "<style\tx>", '<textarea>', '<?x?>', '<!DOCTYPE x>', '<![CDATA[x]]>', '   <pre>',
     '> <script>', '- <style>', '1. > <?x', '- > - <textarea>'].each do |html|
      text = "text\n\n#{html}\n```cpp\n/*\n```\n\n```cpp\n*/ int x = 1;\n```\n"
      error = assert_raises(GuideExamples::Malformed, html) { GuideExamples.examples('README.md', text) }
      assert_equal "README.md:3: #{fault}", error.message, html
    end
    wide = "| Header | Names |\n|---|---|\n| `b.H` | `g()` |\n"
    ['<pre>x</pre>', '<SCRIPT>x</SCRIPT>', '<style x>x</style>', '<?x?>', '<!DOCTYPE x>', '<![CDATA[x]]>',
     "<textarea\n</textarea>"].each do |html|
      text = "| Names |\n|---|\n#{html}\n#{wide}"
      error = assert_raises(GuideExamples::Malformed, html) { GuideExamples.table_names('README.md', text) }
      assert_equal "README.md:3: #{fault}", error.message, html
    end
    ['<pre/>', '<!x>', '<scriptx>', 'text <pre>', '<prex>'].each do |html|
      assert_equal ["int a;\n"], GuideExamples.examples('README.md', "#{html}\n\n```cpp\nint a;\n```\n").map(&:code), html
    end
    assert_equal ["int a;\n"], GuideExamples.examples('a.H', "/// <pre>\n/// @code\n/// int a;\n/// @endcode\n/// </pre>\n")
                                            .map(&:code)
  end

  # GitHub may read as HTML a fence or a comment of HTML below a line that
  # begins a block of HTML that goes on up to a blank line, as <div>,
  # <details> or a tag alone in its line: a fence there hid the block of C++
  # below it (Codex, round 14), and a comment, the block of C++ below its
  # -->, which GitHub shows. One below a line of a guide that begins with a
  # <, with no blank line between them, is an error, also in a quote or in
  # an item of a list, with text between them, or below a line that begins
  # no block, as <5: the rule is coarse. A blank line, also of blanks, ends
  # it, but not a line with only the mark of a quote. A line of a block or
  # of a comment, a line with a < after text, a line of backticks with one
  # in its language and a @code are not one, and a header is not read so
  def test_a_fence_or_a_comment_below_a_line_of_html_is_an_error
    fault = 'a fence or a comment of HTML below a line that begins with a <, with no blank line between them, which ' \
            'GitHub may read as HTML'
    { "<div>\n```cpp\n/*\n```\n\n```cpp\n*/ int x = 1;\n```\n" => 2, "<details>\ntext\n~~~text\nx\n~~~\n" => 3,
      "<div>\n<!--\n\n```text\n-->\n```\n<!-- y -->\n\n```cpp\nbroken(;\n```\n" => 2, "<x>\n<!-- a -->\n" => 2,
      "</div>\n<b>\n```cpp\nint a;\n```\n" => 3, "> <div>\n> ```cpp\n> int a;\n> ```\n" => 2,
      "- <div>\n  ```cpp\n  int a;\n  ```\n" => 2, "<div>\n> ```cpp\n> int a;\n> ```\n" => 2,
      "<div>\n>\n```cpp\nint a;\n```\n" => 3, "  <5\n```cpp\nint a;\n```\n" => 2,
      "1. <a>\n   - ```cpp\n     int a;\n     ```\n" => 2 }.each do |text, line|
      error = assert_raises(GuideExamples::Malformed, text) { GuideExamples.examples('README.md', text) }
      assert_equal "README.md:#{line}: #{fault}", error.message, text
    end
    { "<div>\n\n```cpp\nint a;\n```\n" => ["int a;\n"], "<div>\n \t\n```cpp\nint a;\n```\n" => ["int a;\n"],
      "text <b>\n```cpp\nint a;\n```\n" => ["int a;\n"], "```text\n<div>\n```\n```cpp\nint a;\n```\n" => ["int a;\n"],
      "<!--\n<div>\n-->\n```cpp\nint a;\n```\n" => ["int a;\n"],
      "<div>\n``` a`b\n\n```cpp\nint a;\n```\n" => ["int a;\n"], "<div>\n@code\n" => [] }.each do |text, code|
      assert_equal code, GuideExamples.examples('README.md', text).map(&:code), text
    end
    assert_equal ["int a;\n"], GuideExamples.examples('a.H', "/// <div>\n/// ```cpp\n/// int a;\n/// ```\n").map(&:code)
  end

  # A cell may be empty, also the last one, as in | a | |: it counts
  def test_a_cell_may_be_empty
    { "| Header | Names ||\n|---|---|---|\n| `a.H` | `f()` | text |\n" => [[3, 'f']],
      "| `a.H` | `f()` ||\n|---|---|---|\n" => [[1, 'f']], "| `a.H` | `f()` |||\n|---|---|---|---|\n" => [[1, 'f']],
      "`a.H` | `f()` ||\n---|---|---\n" => [[1, 'f']], "| `a.H` || `f()` |\n|---|---|---|\n" => [],
      "| H | N |\n|---|---|\n| `a.H` | `f()` ||\n" => [[3, 'f']] }.each do |text, names|
      assert_equal names, GuideExamples.table_names('README.md', text).map { |_, line, _, name| [line, name] }, text
    end
    assert_equal ['a', '', 'b', ''], GuideExamples.cells_of('| a || b | |')
  end

  # A span of code is as GitHub shows it: between two runs of backticks as
  # long, without a space at each end if it has one at both and more. A run
  # that ends none is text, and goes, as a backtick in a span
  def test_a_span_of_code_is_as_github_shows_it
    { '``a``' => '`a`', '`` a ``' => '`a`', '` a`' => '` a`', '`  a  `' => '` a `', '` `' => '` `', '`  `' => '`  `',
      '``a`b``' => '`a b`', '``a```b``' => '`a   b`', '```a``' => 'a', '`a``' => 'a', 'x ` y' => 'x  y',
      '`a` and ``b``' => '`a` and `b`', '``a`` `b`' => '`a` `b`', 'no code' => 'no code' }.each do |text, shown|
      assert_equal shown, GuideExamples.code_spans(text), text
    end
  end

  # The cells of a row beyond those of its table are not shown, and are text
  def test_the_cells_of_a_row_beyond_those_of_its_table_are_text
    { "| Header |\n|---|\n| `a.H` | `f()` |\n" => [], "| `a.H` |\n|---|\n| `b.H` | `f()` |\n" => [],
      "Header\n|---|\n| `a.H` | `f()` |\n|---|---|\n| `b.H` | `g()` |\n" => [],
      "| `a.H` | `f()` |\n|---|---|\n| `b.H` | `g()` | `h()` |\n" => [[1, 'f'], [3, 'g']],
      "| N | Header |\n|---|---|\n| `f()` | `a.H` | `g()` |\n" => [[3, 'f']] }.each do |text, names|
      assert_equal names, GuideExamples.table_names('README.md', text).map { |_, line, _, name| [line, name] }, text
    end
  end

  # A table in an item of a list has its rows below the text of the item,
  # with four columns or more, and ends where the item ends
  def test_a_table_in_an_item_of_a_list_counts
    { "- | H | N |\n  | - | - |\n  | `a.H` | `f()` |\n" => [[3, 'f']],
      "- | H | N |\n  | - | - |\n| `a.H` | `f()` |\n" => [], "- | H | N |\n| - | - |\n  | `a.H` | `f()` |\n" => [],
      "- item\n\n  | H | N |\n  |---|---|\n  | `a.H` | `f()` |\n" => [[5, 'f']],
      "1. | H | N |\n   |---|---|\n   | `a.H` | `f()` |\n" => [[3, 'f']],
      "2) | H | N |\n   |---|---|\n   | `a.H` | `f()` |\n" => [[3, 'f']],
      "* | H | N |\n  |---|---|\n  | `a.H` | `f()` |\n" => [[3, 'f']],
      "- | H | N |\n  | - | - |\n      | `a.H` | `f()` |\n" => [],
      "- | H | N |\n  | - | - |\n     | `a.H` | `f()` |\n" => [[3, 'f']],
      "- | H | N |\n\t| - | - |\n  | `a.H` | `f()` |\n" => [[3, 'f']],
      "- | H | N |\n  | - | - |\n  \t| `a.H` | `f()` |\n" => [[3, 'f']],
      "- - | H | N |\n    |---|---|\n    | `a.H` | `f()` |\n" => [[3, 'f']],
      "-   | H | N |\n    |---|---|\n    | `a.H` | `f()` |\n" => [[3, 'f']],
      "> - | H | N |\n>   |---|---|\n>   | `a.H` | `f()` |\n" => [[3, 'f']],
      "- | H | N |\n  | - | - |\n  - `g()` | `b.H`\n" => [], "- # | H | N |\n  |---|---|\n  | `a.H` | `f()` |\n" => [],
      "    - | H | N |\n      |---|---|\n      | `a.H` | `f()` |\n" => [] }.each do |text, names|
      assert_equal names, GuideExamples.table_names('README.md', text).map { |_, line, _, name| [line, name] }, text
    end
  end

  # A table in a quote has its marks in each row, and ends with the quote,
  # which may begin in the first line of an item of a list
  def test_a_table_in_a_quote_counts
    { "- > | H | N |\n  > | - | - |\n  > | `a.H` | `f()` |\n" => [[3, 'f']],
      "1. > | H | N |\n   > |---|---|\n   > | `a.H` | `f()` |\n" => [[3, 'f']],
      "> - > | H | N |\n>   > |---|---|\n>   > | `a.H` | `f()` |\n" => [[3, 'f']],
      "- > - | H | N |\n  >   |---|---|\n  >   | `a.H` | `f()` |\n" => [[3, 'f']],
      "- > | `a.H` | `f()` |\n  > | - | - |\n" => [[1, 'f']],
      "1) > | H | N |\n   > |---|---|\n   > | `a.H` | `f()` |\n" => [[3, 'f']],
      "    - > | H | N |\n  > |---|---|\n  > | `a.H` | `f()` |\n" => [],
      "-> | H | N |\n-> |---|---|\n-> | `a.H` | `f()` |\n" => [],
      "> | H | N |\n> | - | - |\n> | `a.H` | `f()` |\n" => [[3, 'f']],
      "> > | H | N |\n> > |---|---|\n> > | `a.H` | `f()` |\n> | `b.H` | `g()` |\n" => [[3, 'f']],
      ">| H | N |\n>| - | - |\n>  | `a.H` | `f()` |\n" => [[3, 'f']],
      "> | H | N |\n> | - | - |\n| `a.H` | `f()` |\n" => [], "| H | N |\n> | - | - |\n> | `a.H` | `f()` |\n" => [],
      "> | H | N |\n| - | - |\n| `a.H` | `f()` |\n" => [], "> | `a.H` | `f()` |\n| - | - |\n" => [],
      "| `a.H` | `f()` |\n> | - | - |\n" => [], "> | `a.H` | `f()` |\n> | - | - |\n" => [[1, 'f']] }.each do |text, names|
      assert_equal names, GuideExamples.table_names('README.md', text).map { |_, line, _, name| [line, name] }, text
    end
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
    status, out = gate({ 'README.es.md' => "#{HEAD}| `Thing.H` | `thrice()`, `twice()` | |\n| `Other` | `Thing.H` | |\n" })
    assert_equal 1, status
    assert_match(/^\[fail\] a table .*: README\.es\.md:3:\d+: error: .*thrice/, out)
    assert_match(/^\[fail\] a table .*: README\.es\.md:4:\d+: error: .*Other/, out)
    assert_equal 2, out.scan('[fail]').size, out
  end

  # The names of a row of several headers, or of a header with a link, are
  # checked: each has to be in one of its headers
  def test_a_name_of_a_row_of_headers_has_to_be_in_one_of_them
    rows = "| `Other.H`, [`Thing.H`](Thing.H) | `twice()`, `Other` | |\n| [`Thing.H`](Thing.H) | `thrice()` | |\n"
    status, out = gate({ 'README.es.md' => HEAD + rows, 'Other.H' => "struct Other {};\n" })
    assert_equal 1, status, out
    assert_match(/^\[fail\] a table .*: README\.es\.md:4:\d+: error: .*thrice/, out)
    assert_equal 1, out.scan('[fail]').size, out
  end

  # The headers of a table are in the root of the tree, where the compiler
  # looks for them: one that is only in Examples or in Tests fails its row,
  # once, with its place, and the compiler does not look for its names in
  # another header with its name, as math.h of the system (Codex, round 11),
  # as does one that is not in the tree, which is also a file that is not
  # there, and one of a row without names, also in a span of code of two
  # backticks, of a cell of headers after the first one or after the first
  # header of its cell (Codex, round 12), but not one of a cell beyond those
  # of its table, and two cells of a row with the same one fail it once. One
  # in the root and in Examples is that of the root
  def test_the_header_of_a_table_has_to_be_in_the_root
    rows = "| `math.h` | `sin()` | m |\n| `aux.h` | `aux()`, `aux2()` | a |\n| `Thing.H` | `twice()` | t |\n" \
           "| `None.H` | `none()` | n |\n| `math.h` | Helpers | h |\n| `Thing.H` | `twice()` | `aux.h` |\n" \
           "| `Thing.H`, `helpers.h` | `twice()` | b |\n| ``aux.h`` | | c |\n" \
           "| `Thing.H` | `twice()` | t | `aux.h` |\n| `aux.h` | `aux()` | `aux.h` |\n"
    status, out = gate({ 'Tests/math.h' => "int not_sin();\n", 'Tests/helpers.h' => "int helper();\n",
                         'Examples/aux.h' => "int aux();\n", 'Examples/Thing.H' => "\n",
                         'README.md' => "# Guide\n\n#{HEAD}#{rows}" })
    assert_equal 1, status, out
    fault = 'of a table is not in the root of the tree, where the compiler looks for it'
    assert_equal ["[fail] README.md:5: the header math.h #{fault}", "[fail] README.md:6: the header aux.h #{fault}",
                  "[fail] README.md:8: the header None.H #{fault}", '[fail] README.md:8: there is no file None.H',
                  "[fail] README.md:9: the header math.h #{fault}", "[fail] README.md:10: the header aux.h #{fault}",
                  "[fail] README.md:11: the header helpers.h #{fault}",
                  "[fail] README.md:12: the header aux.h #{fault}",
                  "[fail] README.md:14: the header aux.h #{fault}"].sort,
                 out.lines(chomp: true).grep(/fail/), out
    assert_match(/; 3 names of 1 headers$/, out)
  end

  # The summary counts each header once, also one of more than one row or
  # with another one in its cell (Codex, round 12)
  def test_the_summary_counts_each_header_once
    rows = "| `Thing.H` and `Other.H` | `twice()`, `Other` | |\n| `Thing.H` | `twice()` | |\n" \
           "| `Other.H` | `Other` | |\n"
    status, out = gate({ 'README.md' => "# Guide\n\n#{block(PROGRAM)}", 'README.es.md' => HEAD + rows,
                         'Other.H' => "struct Other {};\n" })
    assert_equal 0, status, out
    assert_match(/; 4 names of 2 headers$/, out)
  end

  # The tables are those of the guides: one in a comment of a header of
  # HEADERS is not checked, neither its names nor its headers, though the
  # same one in a guide fails
  def test_a_table_of_a_header_is_not_checked
    table = "| Header | Names |\n|---|---|\n| `Thing.H` | `ghost()` |\n"
    assert_equal 0, gate({ 'net_apps.H' => "/**\n#{table}| `None.H` | |\n*/\n" }).first
    status, out = gate({ 'README.md' => table })
    assert_equal 1, status, out
    assert_match(/^\[fail\] a table names what its header does not have \(README\.md:3\): /, out)
  end

  # The headers of a table, and the header of an example, may declare no
  # Aleph, as one with only global names (CodeRabbit, round 6)
  def test_headers_that_do_not_declare_aleph_are_enough
    other = { 'Other.H' => "struct Other {};\n", 'net_apps.H' => "/** @code\n int a = 1;\n @endcode */\n" }
    table = "# Guide\n\n#{HEAD}| `Other.H` | `Other` | o |\n"
    status, out = gate(other.merge('README.md' => table))
    assert_equal 0, status, out
    status, out = gate(other.merge('README.md' => "#{table}| `Other.H` | `ghost()` | g |\n"))
    assert_equal 1, status, out
    assert_match(/^\[fail\] a table names what its header does not have \(README\.md:5, README\.md:6\): README\.md:6:/,
                 out)
    assert_equal 1, out.scan('[fail]').size, out
    refute_match(/namespace-name/, out)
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

  # A program declares the main of the program: a block whose main is that of
  # a class, with what compiles only out of a function, fails also without
  # --run, and one whose main is signed passes (CodeRabbit, round 6)
  def test_a_program_declares_the_main_of_the_program
    member = "struct S { int main() { return 0; } };\ntemplate <class T> T same(T x) { return x; }\n"
    signed = "template <class T> T same(T x) { return x; }\nsigned main() { return same(0); }\n"
    status, out = gate({ 'README.md' => "text\n#{block(member)}#{block(signed)}" })
    assert_equal 1, status, out
    assert_match(/^\[fail\] README\.md:3: the example does not compile: README\.md:\d+:\d+: error: /, out)
    assert_equal 1, out.scan('[fail]').size, out
  end

  # That declaration takes no name from the program, which may have a main
  # of its own in a namespace without a name (Codex, round 8), and a macro
  # main below the main of the program does not hide it (Codex, round 7)
  def test_the_declaration_of_the_main_of_the_program_takes_nothing_from_it
    programs = ["int guide_entry = 0;\nint main() { return guide_entry; }\n",
                "namespace { int other = 0; }\nint main() { return other; }\n",
                "int main() { return 0; }\nnamespace { constexpr int main = 1; }\n",
                "int main() { return 0; }\n#define main demo_main\n"]
    status, out = gate({ 'README.md' => "text\n#{programs.map { |code| block(code) }.join}" })
    assert_equal 0, status, out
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

  # In both guides; a name with folders is looked for with them, and one with
  # dots or a ++ in it or in its folders is a name too (Codex, round 7). What
  # is not a path of the tree, as a URL or a path with a folder . or .., is
  # not checked, nor is a sum (Codex, round 8), nor a ++ after a digit or a
  # _, as i2++/q.H (Codex, round 9). A header of C, as c-api.h, and a name
  # with two bars in a row are checked, and so is i++/q.H, which may be an
  # expression, but not a header of the system in its brackets, as <gmp.h>
  # (Codex, round 10)
  def test_a_file_that_is_not_in_the_tree_fails
    there = { 'Tests/thing_test.cc' => "\n", 'Examples/Other.H' => "\n", 'Examples/v2.1/here.cc' => "\n",
              'Examples/c++/v2.1/here++.cc' => "\n", 'Examples/C++/Y++.H' => "\n", 'c-api.h' => "\n" }
    names = "`Thing.H`, `thing_example.cc`,\n`thing_test.cc` and `Other.H`"
    paths = "`Examples/thing_example.cc`, `Tests/thing_test.cc`, `Examples/Other.H`,\n" \
            "`Examples/v2.1/here.cc`, `https://example.com/x/Gone.H`, `./Gone.H`, `Examples/../Gone.H`, " \
            "`Examples/./Gone.H`, `../Gone.H`, `Examples/c++/v2.1/here++.cc`, `Examples/C++/Y++.H`, " \
            "`Examples//C++/Y++.H`, `<gone.h>` and `c-api.h`\n"
    sums = "`p.H+q.H`, `++p.H`, `p+q.H`, `p/+q.H`, `i2++/q.H`, `p2++.H`, `p_++.H`\n\n| E | N |\n|---|---|\n" \
           "| `p.H+q.H` | `p()` |\n| `++p.H` | `p()` |\n| `p2++.H` | `p()` |\n| `p_++.H` | `p()` |\n"
    assert_equal 0, gate(there.merge('README.md' => paths + sums, 'README.es.md' => names)).first
    status, out = gate(there.merge('README.md' => "#{paths}`Tests/Other.H`, `Examples/gone.cc`, " \
                                                   "`Examples/v2.1/gone.cc`, `Examples/v2.1/x/gone.cc`, " \
                                                   "`Examples/c++/gone.cc`, `Examples//gone.cc`, `gone++.H`, " \
                                                   "`GONE++.H`, `gone.h`, `Examples/gone.h`, `i++/q.H`, " \
                                                   "`v2.Gone.H` and `v2.gone++.H`\n",
                                   'README.es.md' => "#{names}\n| `None.H` | no names |\n| `none.cc`, `No-ne.C` |\n" \
                                                     "`` Gone.H `` and ``gone.cc``\nText a `b\nc` d `Lost.H` f\n"))
    assert_equal 1, status
    assert_equal ['[fail] README.es.md:3: there is no file None.H', '[fail] README.es.md:4: there is no file No-ne.C',
                  '[fail] README.es.md:4: there is no file none.cc', '[fail] README.es.md:5: there is no file Gone.H',
                  '[fail] README.es.md:5: there is no file gone.cc', '[fail] README.es.md:7: there is no file Lost.H',
                  '[fail] README.md:3: there is no file Examples//gone.cc',
                  '[fail] README.md:3: there is no file Examples/c++/gone.cc',
                  '[fail] README.md:3: there is no file Examples/gone.cc',
                  '[fail] README.md:3: there is no file Examples/gone.h',
                  '[fail] README.md:3: there is no file Examples/v2.1/gone.cc',
                  '[fail] README.md:3: there is no file Examples/v2.1/x/gone.cc',
                  '[fail] README.md:3: there is no file GONE++.H',
                  '[fail] README.md:3: there is no file Tests/Other.H', '[fail] README.md:3: there is no file gone++.H',
                  '[fail] README.md:3: there is no file gone.h', '[fail] README.md:3: there is no file i++/q.H',
                  '[fail] README.md:3: there is no file v2.Gone.H', '[fail] README.md:3: there is no file v2.gone++.H'],
                 out.lines(chomp: true).grep(/fail/)
  end

  # A file that the gate does not read, for any of its errors, fails it with
  # its place, and the gate checks the names of files in it and the other
  # files all the same (CodeRabbit, round 5)
  def test_a_file_that_the_gate_does_not_read_fails_with_its_place
    status, out = gate({ 'README.md' => "See `Gone.H`.\n\n> <!-- a\n\ntext\n",
                         'README.es.md' => "See `None.H`.\n\n```c\\+\\+\nint a;\n```\n",
                         'net_apps.H' => "/** @code{.cpp} int a;\n @endcode */\n", 'tpl_netcapgraph.H' => "/** @code\n int a;\n */\n" })
    assert_equal 1, status, out
    assert_equal ['[fail] README.es.md:1: there is no file None.H',
                  "[fail] README.es.md:3: the language of a fence has a \\ or an &, as GitHub reads an escape or an entity",
                  '[fail] README.md:1: there is no file Gone.H', '[fail] README.md:3: a comment of HTML that does not end',
                  '[fail] net_apps.H:1: a @code with more in its line, which Doxygen takes as code',
                  '[fail] tpl_netcapgraph.H:1: a block of code that does not end'], out.lines(chomp: true).grep(/fail/)
    assert_equal [], out.lines(chomp: true).reject { |line| line.start_with?('guides: ', '[fail] ') }, out
  end

  # A file that the gate cannot read, as one that is not there or a
  # folder, or that is not UTF-8, fails it with its name, and the other
  # files are checked all the same; a mark of the order of the bytes (BOM)
  # at the beginning of a guide goes, as on GitHub (CodeRabbit and Codex,
  # round 6)
  def test_a_file_that_the_gate_cannot_read_fails_with_its_name
    status, out = gate({ 'README.md' => "\uFEFF```cpp\nint a = not_there;\n```\nSee `Gone.H`.\n",
                         'README.es.md' => nil, 'net_apps.H' => :folder, 'tpl_netcapgraph.H' => "/* \xFF */\n".b })
    assert_equal 1, status, out
    fails = out.lines(chomp: true).grep(/\A\[fail\] /)
    assert_equal ['[fail] README.es.md: it cannot be read: No such file or directory',
                  '[fail] README.md:4: there is no file Gone.H',
                  '[fail] net_apps.H: it cannot be read: Is a directory',
                  '[fail] tpl_netcapgraph.H: it is not UTF-8'],
                 fails.grep_v(/: the example /), out
    assert_equal 1, fails.grep(/\A\[fail\] README\.md:2: the example does not compile: README\.md:2:\d+: error: /).size,
                 out
    assert_equal 5, fails.size, out
    assert_equal [], out.lines(chomp: true).reject { |line| line.start_with?('guides: ', '[fail] ') }, out
  end

  # A file with a CR without a LF after it, a NUL, a VT or a FF fails it
  # with its name: GitHub ends a line with a CR, as the fence of the first
  # guide here, which the gate would not see, and GCC and Clang may join a
  # line to the next one through a \ and a CR, a NUL or a LF and a CR, as in
  # the second guide (Codex, round 9); and GitHub does not end a block with
  # a fence that a VT or a FF follows, which are blanks for Ruby (Codex,
  # round 10). A CR before a LF ends a line, as in the files of Windows, and
  # passes
  def test_a_file_with_a_cr_alone_a_nul_a_vt_or_a_ff_fails_with_its_name
    fault = 'it has a CR without a LF after it, a NUL, a VT or a FF'
    status, out = gate({ 'README.md' => "# Guide\n\n```cpp\rint a = not_there;\r```\r\n",
                         'README.es.md' => block("static_assert(sizeof(__FI\\\0\nLE__) == 13);\n"),
                         'net_apps.H' => "/* a\n\r b */\n", 'tpl_netcapgraph.H' => "/* a \v b */\n" })
    assert_equal 1, status, out
    assert_equal ["[fail] README.es.md: #{fault}", "[fail] README.md: #{fault}", "[fail] net_apps.H: #{fault}",
                  "[fail] tpl_netcapgraph.H: #{fault}"], out.lines(chomp: true).grep(/fail/), out
    status, out = gate({ 'README.md' => "# Guide\n\n```cpp\nint a = 1;\n```\f\nint b = not_there;\n```\n" \
                                        "```cpp\nint c = 3;\n```\n" })
    assert_equal 1, status, out
    assert_equal ["[fail] README.md: #{fault}"], out.lines(chomp: true).grep(/fail/), out
    windows = "# Guide\n\n#{block(PROGRAM)}\n#{HEAD}#{ROW}".gsub("\n", "\r\n")
    status, out = gate({ 'README.md' => windows, 'net_apps.H' => "/* Nothing */\r\n" })
    assert_equal 0, status, out
    assert_match(/\Aguides: 2 examples, 1 different, compiled with \S+; 5 names of 1 headers$/, out)
  end

  # A line that goes on in the next one, with a \ at its end, also with
  # blanks after it or before a CR and a LF, fails its file with its place:
  # one of a block of C++ of a guide, in its code, in a comment, in a
  # literal, also a raw string, in a directive, in a quote or at its end:
  # with a raw string whose R a \ parts from its quote, the gate took a line
  # of the string for a directive and passed an example that the compilers
  # reject. And any of a header of HEADERS, also at its end without a LF
  # (Codex, round 11), as Doxygen reads in another way a comment /// that
  # goes on, which may hide a @code (Codex, round 10). A \
  # elsewhere in a line, or at the end of one out of a block of C++ of a
  # guide, is text, as is a ??/ at the end of a line, which is a \ only for
  # a compiler given -trigraphs
  def test_a_line_that_goes_on_in_the_next_one_fails_with_its_place
    fault = 'a line that goes on in the next one, with a \\ at its end, which the gate does not read'
    { "# G\n\n```cpp\nconst char* s = R\\\n\"(a\n)\";\nint main() {}\n```\n" => 4,
      "# G\n\n```cpp\nint a;\nf(); // a \\\n```\n" => 5, "# G\n\n```cpp\nauto s = \"a\\ \nb\";\n```\n" => 4,
      "# G\n\n```cpp\nauto s = R\"(a\\\n)\";\n```\n" => 4,
      "# G\n\n> ```cpp\n> #include \\\t\n> <a.H>\n> ```\n" => 4, "# G\r\n\r\n```cpp\r\nf(); \\\r\n```\r\n" => 4,
      "#ifndef A_H\n/// @code\n/// #if __LI\\\n/// NE__ > 12\n/// @endcode\n" => 3,
      "/** @code\n f(); \\ \n @endcode */\n" => 2, "#define X 1 \\\r\n  + 2\r\n" => 1,
      "int a;\n#define X 1 \\" => 2 }.each do |text, line|
      file = text.start_with?('# G') ? 'README.md' : 'a.H'
      error = assert_raises(GuideExamples::Malformed, text) { GuideExamples.examples(file, text) }
      assert_equal "#{file}:#{line}: #{fault}", error.message, text
    end
    { "# G\n\n```cpp\nauto s = \"a\\n\";\nchar c = '\\\\';\n```\n" => 1,
      "# G\n\nA line \\\nends.\n```text\na \\\n```\n" => 0, "/// @code\n/// auto s = \"\\\\\";\n/// @endcode\n" => 1,
      "/// a \\ b\n" => 0, "# G\n\n```cpp\nf(); // ??/\n```\n" => 1, "/// a ??/\n" => 0 }.each do |text, size|
      file = text.start_with?('# G') ? 'README.md' : 'a.H'
      assert_equal size, GuideExamples.examples(file, text).size, text
    end
    status, out = gate({ 'README.md' => "# Guide\n\n```cpp\nconst char* s = R\\\n\"(\n#include <Thing.H>\n)\";\n" \
                                        "int main() { return 0; }\nnamespace Open {\n```\n",
                         'net_apps.H' => "/// A note \\\n/// @code\n/// int a = 1;\n/// @endcode\n" })
    assert_equal 1, status, out
    assert_equal ["[fail] README.md:4: #{fault}", "[fail] net_apps.H:1: #{fault}"], out.lines(chomp: true).grep(/fail/),
                 out
    assert_match(/\Aguides: 1 examples, /, out)
  end

  # The mark goes in each guide, not only in the first one (Codex, round 7)
  def test_a_mark_of_the_order_of_the_bytes_goes_in_each_guide
    status, out = gate({ 'README.es.md' => "\uFEFF```cpp\nint a = not_there;\n```\n" })
    assert_equal 1, status, out
    assert_match(/^\[fail\] README\.es\.md:2: the example does not compile: README\.es\.md:2:\d+: error: /, out)
    assert_equal 1, out.scan('[fail]').size, out
  end

  # Whatever the encodings that Ruby is given, the gate reads the files and
  # what the compiler says as bytes, and what is not UTF-8 in what the
  # compiler says is a ? (Codex, round 7). And it prints bytes (Codex, round
  # 8). Its tree and its compiler are in folders with a letter out of ASCII,
  # as that of TMPDIR may be: these encodings convert no argument of the
  # gate, as -EISO-8859-1:UTF-8 would (Codex, round 9), also in the locale
  # C, where the name of TMPDIR comes as bytes (Codex, round 10)
  def test_no_encoding_of_ruby_converts_what_the_gate_reads
    %w[-EUTF-8:US-ASCII -EUS-ASCII:UTF-8].map { |e| { 'RUBYOPT' => e } }.each do |env|
      status, out = gate({ 'README.md' => "# Gu\xC3\xADa\n\n#{block("int a = not_there; // \xC3\xA1\n")}",
                           'net_apps.H' => "/* \xFF */\n".b }, env: env, folder: "\xC3\xA1")
      assert_equal 1, status, out
      assert_match(/^\[fail\] README\.md:4: the example does not compile: README\.md:4:\d+: error: /, out)
      assert_match(/^\[fail\] net_apps\.H: it is not UTF-8$/, out)
      assert_equal 2, out.scan('[fail]').size, out
      status, out = gate_with_compiler("printf 'a.H:1: error: \\303\\241 \\377\\n'; exit 1",
                                       env: env, folder: "\xC3\xA1")
      assert_equal 1, status, out
      assert_equal ["\xC3\xA1 ?"], out.scan(/error: (.*)/).flatten.uniq, out
    end
  end

  def test_the_options_of_the_environment_reach_the_compiler
    guide = { 'README.es.md' => block("#ifndef ASKED\n#error not asked\n#endif\nint a;\n") }
    assert_equal 1, gate(guide).first
    assert_equal 0, gate(guide, env: { 'CXXFLAGS' => '-DASKED=1 -O1' }).first
  end

  # The gate with a compiler that reads its input and runs `command`, of sh,
  # in a folder named `folder`, if it gives one, as the tree
  def gate_with_compiler(command, env: {}, folder: nil)
    Dir.mktmpdir do |base|
      dir = folder ? File.join(base.b, folder.b) : base
      FileUtils.mkdir_p(dir)
      compiler = File.join(dir, 'cxx')
      File.write(compiler, "#!/bin/sh\ncat > /dev/null\n#{command}\n")
      File.chmod(0o755, compiler)
      return gate({}, '--cxx', compiler, env: env, folder: folder)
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
      # Only those that do not end have 2 s: one that aborts may take more,
      # as its core goes to a program such as apport, more with a load
      time = reason.source.start_with?('does not end') ? %w[--timeout 2] : []
      status, out = run_gate({ 'README.es.md' => block(code) }, *time)
      assert_equal 1, status, code
      assert_match(reason, out)
      assert_equal 1, out.scan('[fail]').size, out
    end
  end

  # Only the link sees a program whose main is only declared, or is not the
  # function of the global namespace: one in a namespace without a name, one
  # that a using-directive or a using-declaration brings (Codex, round 9),
  # or a type, an enumerator or a concept. As
  # the header of the script declares, it passes without --run, and fails
  # with it
  def test_with_run_a_program_without_the_main_of_the_program_fails
    no_main = /does not compile: .*undefined reference to .main'/
    { "int main();\ntemplate <class T> T id(T x) { return x; }\n" => no_main,
      "namespace {\nint main() { return 0; }\n}\n" => no_main,
      "namespace other {\nint main() { return 0; }\n}\nusing namespace other;\n" => no_main,
      "namespace other {\nint main() { return 0; }\n}\nusing other::main;\n" => no_main,
      # One that does not seem to be a program fails by the error of its body
      "struct main {};\nint f() { return 0; }\n" => /does not compile: .*error: /,
      "enum Mode { main, other };\nint f() { return main; }\n" => /does not compile: .*error: /,
      "template <class T> concept main = true;\n" => /does not compile: .*error: / }.each do |code, reason|
      assert_equal 0, gate({ 'README.md' => block(code) }).first, code
      status, out = run_gate({ 'README.md' => block(code) })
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

  # The path of a program is one argument, whatever it has
  def test_run_takes_a_path_with_spaces
    Dir.mktmpdir do |root|
      dir = File.join(root, 'a b; c')
      Dir.mkdir(dir)
      output, status, late = GuideExamples.run(script(dir, "echo done\n"), dir, 5)
      assert_equal ["done\n", 0, false], [output, status.exitstatus, late]
    end
  end

  # A group of processes to go to, that of a process that the block gets
  def with_other_group
    other = Process.spawn('sleep', '60', pgroup: true)
    yield other
  ensure
    if other
      Process.kill('KILL', other)
      Process.wait(other)
    end
  end

  # A program that leaves its group is still asked to end out of time, and
  # killed if it does not: it does not keep the gate waiting
  def test_run_ends_a_program_that_leaves_its_group
    with_other_group do |other|
      Dir.mktmpdir do |dir|
        { false => 15, true => 9 }.each do |deaf, signal|
          program = File.join(dir, 'example')
          File.write(program, "#!/usr/bin/env ruby\n#{"Signal.trap('TERM', 'IGNORE')\n" if deaf}" \
                              "Process.setpgid(0, #{other})\nFile.write('pid', Process.pid)\nputs 'begun'\n" \
                              "$stdout.flush\nsleep\n")
          File.chmod(0o755, program)
          runner = Thread.new { seconds_of { GuideExamples.run(program, dir, 1) } }
          unless runner.join(10)
            Process.kill('KILL', File.read("#{dir}/pid").to_i)
            flunk 'the gate waits for a program out of its group'
          end
          elapsed, (output, status, late) = runner.value
          assert_equal ["begun\n", signal, true], [output, status.termsig, late]
          assert_operator elapsed, :<, 1 + GuideExamples::GRACE + 1
        end
      end
    end
  end

  # If the gate stops when the program has ended, but before what it left in
  # its group is killed, as with ^C then, the group is killed all the same
  def test_run_kills_the_group_if_it_stops_when_the_program_has_ended
    stopped = Class.new(StandardError)
    real = GuideExamples.method(:send_signal)
    calls = 0
    GuideExamples.define_singleton_method(:send_signal) do |signal, target|
      raise stopped if (calls += 1) == 1  # the first one, which kills the group

      real.call(signal, target)
    end
    Dir.mktmpdir do |dir|
      program = script(dir, "(sleep 2; touch alive) &\necho done\n")
      assert_raises(stopped) { GuideExamples.run(program, dir, 30) }
      sleep 3
      refute File.exist?("#{dir}/alive"), 'what it left in its group runs on'
    end
  ensure
    GuideExamples.define_singleton_method(:send_signal, real) if real
  end

  # Once the gate has the status of the program, its pid may be of another
  # process: if the gate stops then, it kills the group, but not that pid
  def test_run_does_not_signal_a_program_that_it_has_waited_for
    stopped = Class.new(StandardError)
    real_signal = GuideExamples.method(:send_signal)
    real_group = GuideExamples.method(:group_of)
    targets = []
    GuideExamples.define_singleton_method(:group_of) { |_pid| 1 }  # as if another process had the pid
    GuideExamples.define_singleton_method(:send_signal) do |signal, target|
      targets << target
      raise stopped if targets.size == 1  # the first one, which kills the group

      real_signal.call(signal, target)
    end
    Dir.mktmpdir do |dir|
      assert_raises(stopped) { GuideExamples.run(script(dir, "echo $$ > pid\n"), dir, 30) }
      group = targets.first
      assert group.negative?, "it signals #{targets}"
      assert_equal [group, group], targets, 'the group, and again'
      refute_includes targets, File.read("#{dir}/pid").to_i
    end
  ensure
    GuideExamples.define_singleton_method(:send_signal, real_signal) if real_signal
    GuideExamples.define_singleton_method(:group_of, real_group) if real_group
  end

  # Out of time, while the program is in its group, the gate signals the
  # group, which has the program, and not the program apart
  def test_run_signals_the_group_of_a_program_that_is_in_it
    real_signal = GuideExamples.method(:send_signal)
    targets = []
    GuideExamples.define_singleton_method(:send_signal) do |signal, target|
      targets << target
      real_signal.call(signal, target)
    end
    Dir.mktmpdir do |dir|
      _, status, late = GuideExamples.run(script(dir, "trap '' TERM\nsleep 30\n"), dir, 1)
      assert_equal [9, true], [status.termsig, late], 'deaf to TERM, it was there when the gate asked it to end'
      refute_empty targets
      assert targets.all?(&:negative?), "it signals #{targets}"
    end
  ensure
    GuideExamples.define_singleton_method(:send_signal, real_signal) if real_signal
  end

  # A signal to a process or a group that is not there is not an error, nor
  # is one to a process of another user; and a process that is not there
  # has no group
  def test_signals_to_processes_that_are_not_there_are_not_errors
    gone = Process.spawn('true')
    Process.wait(gone)
    assert_nil GuideExamples.send_signal(0, gone)  # 0 only asks whether the gate could signal it
    assert_nil GuideExamples.send_signal(0, -gone)
    assert_nil GuideExamples.group_of(gone)
    return if Process.euid.zero? or not File.exist?('/proc/1') or File.stat('/proc/1').uid == Process.euid

    assert_nil GuideExamples.send_signal(0, 1)
  end

  # If the anchor of the group does not begin, its error is the one that
  # the gate gives
  def test_run_of_an_anchor_that_does_not_begin_gives_its_error
    real = Process.method(:spawn)
    Process.define_singleton_method(:spawn) { |*_args, **_options| raise Errno::ENOENT, 'sleep' }
    Dir.mktmpdir do |dir|
      program = script(dir, "echo done\n")
      assert_raises(Errno::ENOENT) { GuideExamples.run(program, dir, 5) }
    end
  ensure
    Process.define_singleton_method(:spawn, real) if real
  end

  # The program and the anchor of its group are waited for: run leaves no
  # process of its own, also with a program out of time
  def test_run_leaves_no_process
    real = Process.method(:spawn)
    spawned = []
    Process.define_singleton_method(:spawn) do |*args, **options|
      real.call(*args, **options).tap { |pid| spawned << pid }
    end
    Dir.mktmpdir do |dir|
      [["echo done\n", 5], ["sleep 30\n", 1]].each do |code, seconds|
        spawned.clear
        GuideExamples.run(script(dir, code), dir, seconds)
        assert_equal 2, spawned.size
        spawned.each { |pid| assert_raises(Errno::ECHILD, code) { Process.wait(pid, Process::WNOHANG) } }
      end
    end
  ensure
    Process.define_singleton_method(:spawn, real) if real
  end

  # If the gate stops before it waits for the program, it kills the program
  # and its group, and the error is that of the gate
  def test_run_kills_a_program_that_it_does_not_wait_for_yet
    stopped = Class.new(StandardError)
    real = Process.method(:detach)
    taken = nil
    Process.define_singleton_method(:detach) do |pid|
      taken = pid
      raise stopped
    end
    Dir.mktmpdir do |dir|
      assert_raises(stopped) { GuideExamples.run(script(dir, "sleep 30\n"), dir, 30) }
    end
    status = nil
    50.times do
      break if (status = Process.wait2(taken, Process::WNOHANG)&.last)

      sleep 0.1
    end
    if status.nil?  # its group is that of the anchor of run, not one of its own
      begin
        Process.kill('KILL', -Process.getpgid(taken))
      rescue Errno::ESRCH
        nil
      end
      Process.wait(taken)
      flunk 'the program runs on'
    end
    assert_equal 9, status.termsig
  ensure
    Process.define_singleton_method(:detach, real) if real
  end

  # Whether a process runs: not if it is gone, nor if it has ended, as a
  # zombie (Z), which waits for its parent, or a dead one (X), which its
  # parent is taking: that is a moment, but a test that looks just when the
  # parent takes it sees it, more with a load
  def running?(pid)
    not %w[Z X].include?(File.read("/proc/#{pid}/stat").rpartition(')').last.lstrip[0])
  rescue Errno::ENOENT, Errno::ESRCH
    false
  end

  # If the gate stops while an example runs, as with ^C, the example stops
  # with it, though it is in a group of its own, where the signal does not
  # reach it, and also if it left that group
  def test_an_example_that_runs_stops_with_the_gate
    with_other_group do |other|
      ['', "  setpgid(0, #{other});\n"].each do |leave|
        Dir.mktmpdir do |dir|
          mark = File.join(dir, 'pid')
          code = "#include <fstream>\n#include <unistd.h>\n\nint main()\n{\n#{leave}" \
                 "  std::ofstream(\"#{mark}\") << getpid() << '\\n';\n  pause();\n}\n"
          with_library do |library|
            tree({ 'README.md' => "text\n#{block(code)}" }) do |root|
              gate = Process.detach(Process.spawn('ruby', SCRIPT, '--root', root, '--cxx', CXX, '--jobs', '1', '--run',
                                                  '--library', library, %i[out err] => File::NULL))
              begun = Process.clock_gettime(Process::CLOCK_MONOTONIC)
              sleep 0.05 until File.size?(mark) or not gate.alive? or
                               Process.clock_gettime(Process::CLOCK_MONOTONIC) - begun > GATE_LIMIT
              assert File.size?(mark), "the example does not begin in #{GATE_LIMIT} s, or the gate ends before it"
              example = File.read(mark).to_i
              Process.kill('INT', gate.pid)
              assert gate.join(GATE_LIMIT), "the gate does not end in #{GATE_LIMIT} s after ^C"
              deadline = Process.clock_gettime(Process::CLOCK_MONOTONIC) + 5
              sleep 0.05 while running?(example) and Process.clock_gettime(Process::CLOCK_MONOTONIC) < deadline
              refute running?(example), "the example runs on#{' out of its group' unless leave.empty?}"
            ensure
              Process.kill('KILL', gate.pid) if gate&.alive?
              Process.kill('KILL', example) if example and running?(example)
            end
          end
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
