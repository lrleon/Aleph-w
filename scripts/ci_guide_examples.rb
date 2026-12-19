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
#     its fence is its language (```cpp), and a block in a quote (>), in an
#     item of a list or in a quote that begins in one counts too, but not
#     one in a comment of HTML (<!-- -->). It passes if it compiles as the
#     body of a function, but for its lines up to the last #include, and on
#     to the #endif of each #if open there, which stay above it, or, if it
#     names main out of its comments and literals, as a program, as it is,
#     which has to declare the main of the program, and not only a main of a
#     class: what it uses has to be in the block. One with a line that begins
#     with the definition of main() is tried first as a program, and its
#     errors are those that the gate gives if it compiles in neither way.
#     Code that is not meant to compile goes in a block of another kind
#     (```text), where a fence of C++ is text. A block or a comment that is
#     open where the guide ends is an error, though GitHub ends it there, as
#     are a comment that does not end in its quote, whose end hides on GitHub
#     all that follows it, a fence whose language has a \ or an &, as c\+\+,
#     which GitHub reads as c++, a line that begins a block of HTML that
#     goes on past blank lines up to its end, as <pre>, <script>, <style>,
#     <textarea>, <?, <! and a capital letter or <![CDATA[, in which GitHub
#     reads no Markdown, and a fence or a comment of HTML below a line that
#     begins with a <, with no blank line between them, which GitHub may
#     read as HTML of a block that goes on up to a blank line, as <div> or
#     <details>. So are a line of a block with a \ at its end, also with
#     blanks after it or in a raw string, which the gate does not join to
#     the next one as the compilers do, and would read in another way, as a
#     raw string whose R a \ parts from its quote, and a line of a block,
#     also of a header, with a raw string that does not end in it, also in a
#     comment, whose lines may have other blanks before them for a reader
#     (see below), or with a #line or a mark of a line, as # 1, also with
#     %: for the #, or with comments as blanks, as #/**/line 1 or the end of
#     one that may begin above it, as */ #line 1, where all before a */ may
#     be a comment, and a # that a comment that goes on in the next line
#     follows, which may hide one: the gate numbers the lines of each way
#     with a #line of its own, which would override it;
#   - the examples in the comments of the headers of HEADERS, as Doxygen
#     reads them, with their header included: between @code or \code, of
#     C++, as {.cpp} or {cpp}, or of no language, and its end, or in a ```cpp
#     block or in one of no language, which Doxygen shows as that of a @code,
#     but not in a comment of HTML. A @code with more in its line,
#     which Doxygen takes as code, as in @code{.c++}, is an error, as is a
#     line of the header with a \ at its end, also with blanks after it, in
#     a comment or in its code: Doxygen reads a comment /// that goes on in
#     the next line in another way than the gate. The list is to grow, but
#     not with a header with such a line, as a macro of more than one line:
#     the examples of the other headers are not checked. A @code, a \code
#     or a fence of ``` or ~~~ in none of the comments that the gate reads is
#     an error too: one in code or in a literal, as "@code" or the three
#     operators of ~~~x, or in a comment that the gate does not see as the
#     compilers and Doxygen do, as one below a raw string whose delimiter has
#     a " (see below). So are a block and a comment of HTML that do not end in
#     the comment where they begin, which Doxygen reads in another way: a
#     block that goes on past a line with code, also before a comment, as
#     int x; /// y, past a // in a block of ///, or in another /* comment, as
#     one that a // or a /* comment, which Doxygen does not read, opens above
#     a comment of Doxygen, and a comment of HTML, which Doxygen ends with its
#     comment. So are a block of code and a comment of HTML in a quote, or
#     below one with no blank line between them: Doxygen leaves in the code
#     the > of some quotes, as of >@code or of one in an item of a list, or
#     tags of HTML. So is a fence that is not alone in its line, with no more
#     than three spaces before it, and after it the letters of its language,
#     or none, as ``` cpp, ```c++, ```{.cpp}, or one after the mark of an
#     item of a list: Doxygen shows as code what follows the letters, and
#     takes for the beginning of a block the end of one that it does not see
#     begin. So is a */ in a fence of C++ of a comment ///, which Doxygen
#     shows with a &zwj; in it, and not in a @code. So is a comment of HTML
#     that is not alone in its lines, as one after text, or with more after
#     its first --> in its line, as a @code, or one that begins with <!--> or
#     <!--->, which Doxygen ends in other places than the gate. So is a
#     @code, a \code or a fence in a comment of HTML, or in a line of a block
#     but for the one that ends it, which in a block of a fence is one as
#     that which begins it, and not a longer one: Doxygen reads no Markdown
#     in a <pre>, nor Markdown or HTML in a @verbatim, a @latexonly or a
#     @dot, where a fence or a <!-- that the gate reads hid from it a @code
#     that Doxygen shows below.
#     The lines /// and //! of a block, each alone in its line, are one
#     comment, also with blank lines between them, which are lines of its
#     blocks, as Doxygen shows them, and so are the // of one in // comments,
#     which Doxygen does not show;
#   - the tables, as GitHub shows them, also in a quote or in an item of a
#     list: a row, a row of dashes with a bar or a colon below it, as
#     |---|---| or :--, and the rows up to a blank line or another block. A
#     cell may be empty, and a span of code has as many backticks as it
#     wants: ``a`` is `a`. In a row that names a header, as `Dijkstra.H` or
#     `ca-c-api.h`, or more than one, with a link of any kind or not, apart
#     by commas, slashes or words, as `a.H`, `b.H` and `c.H`, or by a comma
#     and a word, as `a.H`, or `b.H`, the names of the cell that goes with
#     it have to be in one of those headers, in the namespace Aleph or in
#     the global one, and the headers of each cell of headers of the row, with
#     names in it or not, in the root of the tree, where the compiler looks
#     for them. A cell with more than headers and what parts them is text,
#     though GitHub may show only headers in it, as with an escape, an entity,
#     HTML or emphasis, as `a.H`\, `b.H` or `a.H`&#44; `b.H`: the names of its
#     row are not checked. A link that GitHub does not take, as
#     [`a.H`](two words), or [`a.H`][none] with no [none]:, is one for the
#     gate, which checks the names of its row. Of a name, only its class or
#     its function is checked: arguments, as in `Thing<T>` or `twice (1)`, and
#     members, as in `Thing::get()`, are text. A line with a bar out of a
#     table is text, as are a row in a block of code or in a comment of HTML
#     and the cells of a row beyond those of its table;
#   - the files that a guide names, as `Dijkstra.H`, `ca-c-api.h`,
#     `dijkstra_example.cc` or `Examples/dijkstra_example.cc`: they have to
#     be in the root, in Examples or in Tests, with the folders of their
#     names, which may have dots, as Examples/v2.1/x.cc, or two bars in a
#     row, as Examples//x.cc. A name may have the ++ of C++ after a letter,
#     as ah_stdc++_utils.H, and a -, so that p.H-q.H is one, as is i++/q.H,
#     which may be an expression, and as are rect.h and --rect.h, which may
#     be the member h of an object: a guide says it in another way, as the
#     member `h` of `rect`. One with a folder . or .. is not checked, nor
#     one with another character than the letters and the digits of ASCII,
#     _, -, a dot, a / and the ++ after a letter, as a blank, a letter out
#     of ASCII or the @ of `api@2.h`, which is not a header for the tables
#     either, nor one with a dot that begins it or that follows another,
#     nor a header of the system in its brackets, as `<gmp.h>`.
#
# An error of a file, as a block that does not end, fails the gate with its
# place; its examples and its tables are not checked then, but the names of
# files in it and the other files are. A file that the gate cannot read,
# that is not UTF-8, or that has a CR without a LF after it, a NUL, a VT or
# a FF, which GitHub and the compilers read in other ways, fails it too,
# and the other files are checked. A mark of the order of the bytes (BOM)
# at the beginning of a file goes, as on GitHub. The files, and what the
# compiler says, are read as bytes: no encoding that Ruby is given, as with
# RUBYOPT=-EUTF-8:US-ASCII, converts them. Its arguments and its
# environment are not: with an internal encoding other than the external
# one, as with RUBYOPT=-EISO-8859-1:UTF-8, Ruby may convert the arguments
# of the gate, and with one other than that of the system, as with
# -EUTF-8:ISO-8859-1, its environment too, so that a folder, a compiler or
# an option with a letter out of ASCII is not found. An argument that is
# not valid in the external encoding, as a folder whose name is in
# Latin-1 in a locale of UTF-8, stops the gate with an error of Ruby,
# before it reads a file.
#
# Some Markdown is read in another way than GitHub reads it: a quote, an
# item of a list or the first row of a table in an item of a list, with four
# spaces or more before it; a block that ends with the item of a list that
# holds it, without its fence; a fence, or the beginning of a comment of
# HTML, with four spaces more than the column of what holds it, which GitHub
# shows as code of no language; the end of a block whose fence has one to
# three spaces more than that column, which the gate takes with up to three
# spaces more than the fence, and GitHub with up to three more than the
# column; a line below a row of a table that begins a block of HTML that
# goes on up to a blank line, as <div> or a tag alone in its line, which
# ends the table on GitHub, and not for the gate, which checks the rows
# below it, as it checks a table in such a block, as one below a <details>
# with no blank line between them; and a comment of HTML that the item of a
# list that holds it ends before its -->, which the gate ends in the next
# line with -->, and which hides on GitHub all up to the next --> of HTML. A
# tab before a fence, or after the mark of an item, is one space; the name of
# a file in a comment of HTML is checked, and one in a span of code that goes
# on in another line is not. An item of a list numbered from other than 1
# just below a paragraph, which GitHub reads as text of the paragraph, is an
# item. In a table, a row with four spaces or more before it, or that begins
# with ``` and not with a bar, ends the table; a row in the next item of a
# list, or in its quote, goes on the table of the item before it; a table
# that begins in a paragraph of an item of a list after its first one is read
# as out of the item: a row with fewer blanks than the column of the item
# goes on the table, which GitHub ends there, and one with four or more ends
# it, which GitHub keeps in it up to three more than that column; a first row
# that is || alone, which GitHub reads as one empty cell, begins no table; a
# link with a title or with ( in its target, or a reference with \], hides
# the names of its row; and a name with Aleph:: is found in the global
# namespace too, as Aleph::printf. A \` before a span pairs the backticks of
# its line in another way, and a name of a file is read in each line as it is
# too: it is checked also where GitHub shows no span of it, as after a \`, in
# a block of code of another language or in a cell beyond those of its table,
# and not in a span with blanks around it after one that comes from the line
# before.
#
# In a header, Doxygen takes as C or C++ too a fence or a @code of other
# names, as h, hpp, hxx, c or H, and a @code of a language that begins with
# cpp, as {cpp-x}, which the gate does not read. It opens a block with
# @code2 and \\@code too, and not with @@code or a @code in a span of code,
# which are errors for the gate, as one in a comment that is not of Doxygen,
# whose blocks the gate reads. It ends a block with a @endcode after code in
# its line or with more after it, which the gate does not; it shows as a line
# of code the braces of @code { .cpp }, with blanks before and in them,
# which the gate compiles without it; it drops the first * of a line of code
# that begins with one, as **q = 3, in a comment without a * in the margin
# of its lines; and it shows a ' of the code as a &rsquo; below a ` that
# pairs with no other, and a \ before a <, a > or an & of the code below a
# <![CDATA[.
#
# Nor does the gate read as Doxygen 1.9.8 what follows, which no header of
# HEADERS has. With each one, an example passes the gate and Doxygen shows
# other code, which may not compile:
#
#   - a line with two blanks after its /// and no more, below a quote:
#     Doxygen goes on with the quote, and shows the block below it, of a
#     fence or of a @code, with a </blockquote> in its code;
#   - a character just after the /// of a line, as a #, a ! or a <, which
#     Doxygen drops and the gate reads: in a line of a fence, as in
#     ///#include <a.H>, ///!x or ///< 2, where ///!true, which Doxygen
#     shows as true, fails the gate; and in ///# > a, a quote for Doxygen,
#     below which the gate does not stop at a block. In a @code, Doxygen
#     shows the character;
#   - a fence in a @verbatim, which the gate pairs with one below it, out
#     of the @verbatim, so that it reads other blocks than those that
#     Doxygen shows; one of no language that ends in its @verbatim is
#     compiled, and fails the gate;
#   - an @icode in lines of its own, whose code Doxygen shows as that of a
#     @code, and the gate does not read, and an @endicode in a line of a
#     fence, where Doxygen ends the block;
#   - a /** in a line of a fence of a comment ///, as in a literal, which
#     Doxygen shows with a &zwj; in it, as it does with a */, which stops
#     the gate. In a @code, Doxygen shows it as it is;
#   - a * of the margin of a /* comment with code just after it, as in
#     *-1, in a fence: the gate takes it for the margin, and Doxygen shows
#     it. In a @code, Doxygen takes it for the margin too;
#   - a command of Doxygen in a line of a block, as in a literal: an alias
#     of the Doxyfile, as @thread_safety, which Doxygen expands in a fence,
#     and a @cond with its @endcond, which it takes out, also in a @code;
#   - a tab in a line of a block, as in a literal, which Doxygen shows as
#     the spaces of its TAB_SIZE, also in a @code.
#
# They are of one kind: the gate reads again, in its way, the comments that
# Doxygen reads. The gate is to take the examples of a header from the XML
# that Doxygen writes, and to compile what is shown.
#
# In C++, a main that comes from a macro is not seen, and such a block is a
# body. A ' in a hexadecimal number with a fraction, as 0x1.A'Bp0, is read
# in another way than the compiler reads it, and may hide a main or show
# one. A directive with the digraph %:, as %:include, is code for the gate,
# which puts it in main, where an include fails, and a ??/ at the end of a
# line, which is a \ for a compiler given -trigraphs, is not one for the
# gate. Nor does the gate read as the compilers do a raw string whose
# delimiter has a ", as R""(x)"", a // or a /* in the brackets of an
# #include, as <a//b.H>, a comment of more than one line in a directive,
# but for one between its # and its name, which stops the gate, or, with
# Clang, a blank out of ASCII, as U+00A0, which GCC does not take: below
# one of them, an example that the compilers take may fail,
# as the gate may put its main in a comment, a literal or a branch of an
# #if that is not compiled. A program that lacks the } of its main does
# not pass with that of the main of the gate, though: the way of a body
# declares a type above its main and asks for it below its } (OPENED and
# CLOSED), a } that follows the last line of the block, as in the main of a
# reader. A block that makes an error of a warning with a #pragma may fail
# by what the gate puts around it: with Clang, by
# -Wmissing-variable-declarations, as CLOSED defines a variable, or by
# -Wreserved-identifier, as the names of the gate are those that C++ keeps
# for compilers. An example that the files have more than once is compiled
# once, in its first place, unless it names __LINE__, __FILE__ or
# source_location, also in a comment or in a literal, through which what it
# does may change with its place: one that takes its place in another way
# is checked only in the first, as one that takes it from a macro of a
# header, from a name that ## makes, as with __LI and NE__, or from an
# argument by default of a function of a header, or one whose lambda Clang
# names with its place. A #line after a */ in a literal or after a //, as
# in "*/ #line 1", stops the gate, though it is text: the gate does not tell
# whether a comment begins above it. The column of a line of a block, as
# std::source_location gives it, may be another for the gate than for a
# reader: GitHub takes a tab before it as up to four spaces, and Doxygen
# keeps its blanks past those of the line of its block with the fewest.
#
# Without --run, an example is not linked: a program whose main is only
# declared, or is not the function of the global namespace, as one in a
# namespace without a name, one that a using-directive or a
# using-declaration brings, a type, an enumerator, a concept or, with
# Clang, a variable template, passes, and fails with --run. A program that
# has the main of the program and another main that the global namespace
# shows, as one in an inline namespace, fails: the declaration that ends
# its way of a program finds both. A header in a folder, as `a/b.H`, is
# not one for the tables, and the names of its row are not checked. A
# header of HEADERS, or of a table, that makes Aleph an alias, as with
# `namespace Aleph = impl;`, does not compile with USING, which declares
# the namespace Aleph.
#
#   ruby scripts/ci_guide_examples.rb [--jobs N] [--cxx g++] [--root DIR]
#        [--run --library FILE] [--timeout SECONDS]
#
# With --run, the examples are linked with the library too, and run, each in
# an empty directory and in a group of processes of its own: they have to
# end in time and with the status 0. What one leaves running in its group
# when it ends is killed, as are one out of time, or one that runs when the
# gate is stopped, as with ^C, and their groups, also if the program left
# its group. Another process that leaves the group, as with setsid, is not
# killed, but the gate does not wait for it. The options of CXXFLAGS and
# LDFLAGS are added to those of the script. The compiler runs in the C
# locale: with its catalogs installed, GCC writes its diagnostics in the
# language of the locale.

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
  # What goes below the headers of a unit, for its names to be found in Aleph
  # too: the declaration of Aleph, for the directive to compile also if the
  # headers do not declare it, as one with only global names
  USING = "namespace Aleph {}\nusing namespace Aleph;\n"
  # What makes an example do what it does in another way in another place,
  # which its directive #line gives to it: its line or its file, as through
  # std::source_location. One in a comment or in a literal counts too: to
  # compile an example in one place more does no harm, and to take its code
  # for a literal, as a reader of C++ as simple as TEXT may, hides a fault
  PLACED = /\b(?:__(?:LINE|FILE|FILE_NAME)__|__builtin_(?:LINE|FILE|FILE_NAME|source_location)|source_location)\b/

  # A piece of code of a file, whose first line is `line`
  Example = Struct.new(:file, :line, :code)
  # What the compiler gets, and the places of the files that it comes from;
  # `other` is the example in the other way, tried if `source` does not compile
  Unit = Struct.new(:source, :places, :other)
  # A text that the gate does not read, as one with a block that does not
  # end: it fails the gate, with its place
  Malformed = Class.new(RuntimeError)

  module_function

  # A mark of a quote of Markdown, which holds what follows it in the line
  QUOTE = /\A {0,3}>[ \t]?/
  # The mark of an item of a list, with the spaces before and after it
  ITEM = /[ \t]*(?:[*+-]|\d{1,9}[.)])[ \t]+/
  # A mark of a quote in the line where the quote begins, after the marks of
  # the items of lists that hold it, if it begins in their first line: - > a
  BEGIN_QUOTE = /\A(?: {0,3}(?:[*+-]|\d{1,9}[.)])[ \t]+)* {0,3}>[ \t]?/
  # The language of a command of Doxygen, in braces, as Doxygen 1.9.8 takes
  # it: {.cpp}, {cpp}, { .cpp } or {}, for its own. In {.c++} or {.}, the
  # braces are code
  LANGUAGE = /[ \t]*\{[ \t]*(?:\.?([A-Za-z_][\w-]*))?[ \t]*\}/
  # A line that opens a block: after the marks of the items of lists that
  # hold it, if it is their first line, a fence, as ```cpp, or a command of
  # Doxygen, as @code{.cpp}
  OPEN = /\A((?:#{ITEM})*[ \t]*)(?:(`{3,}|~{3,})(.*)|[@\\]code(?:#{LANGUAGE})?)\s*\z/
  # A line that begins a comment of HTML, in the same way
  COMMENT = /\A(?:#{ITEM})*[ \t]*<!--/
  # A line that begins a block of HTML that goes on past blank lines up to
  # its end, in the same way: <pre>, <script>, <style> or <textarea>, of any
  # case, before a blank, a > or the end of the line, <?, <! and a capital
  # letter, or <![CDATA[. GitHub reads no Markdown in it: a fence in it hid
  # the block of C++ below it, and a table in it, the names of the one below
  # it (Codex, round 14). In a guide, it stops the gate
  HTML_BLOCK = /\A(?:#{ITEM})*[ \t]*<(?:\?|![A-Z]|!\[CDATA\[|(?i:script|pre|style|textarea)(?:[ \t>]|\z))/
  # What the gate says of such a line, after its place
  HTML_BLOCK_FAULT = 'a block of HTML that goes on past blank lines up to its end, as <pre> or <?, in which ' \
                     'GitHub reads no Markdown'
  # A line that begins with a <, in the same way, as one that may begin a
  # block of HTML that goes on up to a blank line, as <div>, <details> or a
  # tag alone in its line. GitHub may read as HTML of the block a fence or a
  # comment of HTML below it, with no blank line between them, which the
  # gate read as Markdown: a fence there hid the block of C++ below it
  # (Codex, round 14), and a comment, one that GitHub shows. In a guide,
  # they stop the gate
  TAG = /\A(?:#{ITEM})*[ \t]*</
  # What the gate says of such a fence or comment, after its place
  TAG_FAULT = 'a fence or a comment of HTML below a line that begins with a <, with no blank line between them, ' \
              'which GitHub may read as HTML'
  # A command of Doxygen that opens a block, wherever it is in a line, as
  # Doxygen 1.9.8 takes it: also after a letter, as in a@code.org, but not
  # after a backslash, as in \@code
  COMMAND = /(?<!\\)[@\\]code\b/
  # The names of C++ after a fence, and in a command of Doxygen
  CPP = /\A(?:cpp|c\+\+|cxx|cc)\z/i

  # The C++ blocks of a guide, or those of the comments of a header, whose
  # code begins in the column of the mark that opens the block: up to that
  # column, its lines lose their spaces, and only them. A fence ends with
  # another of the same character, with no more than three spaces before
  # the column of the first one: in a guide, one at least as long, as in
  # CommonMark; in a header, one as long, as Doxygen ends it, and a longer
  # one stops the gate (INNER_FAULT). A block of another language is
  # skipped whole: a fence in it is text, as in a comment of HTML, which
  # ends in the first line with -->, and which Doxygen skips too.
  # A block in a quote ends with it, in the first line without its marks, and
  # a comment in a quote has to end in it. In a guide, @code is text; in a
  # header, one out of the comments that the gate reads stops it, as does a
  # fence (hidden_mark), and a block or a comment of HTML of a header has to
  # end in the comment where it begins (comment_lines), out of a quote and
  # not just below one (QUOTED); a fence of a header has to be alone in its
  # line with its language (FENCE), and so has a comment of HTML in its lines
  # (ALONE), and a MARK in a comment of HTML or in a line of a block, but for
  # the one that ends it, stops the gate (INNER_FAULT), as does a */ in a
  # fence of C++ (END_FAULT). In a guide, a block of HTML that goes on up to
  # its end stops the gate (HTML_BLOCK), as does a fence or a comment of HTML
  # below a line that begins with a <, with no blank line between them (TAG).
  # A #line in a block stops it (LINE_MARK), as does a raw string that does
  # not end in its line (LONG_RAW). The numbers of the lines in blocks and
  # comments go to `inside`
  def examples(file, text, inside = [])
    guide = file.end_with?('.md')
    at = text =~ GOES_ON unless guide
    raise Malformed, "#{file}:#{text[0, at].count("\n") + 1}: #{GOES_ON_FAULT}" if at
    lines = guide ? text.each_line.with_index(1).map { |line, n| [n, line.chomp] } : comment_lines(text)
    hidden = hidden_mark(text) unless guide
    raise Malformed, "#{file}:#{hidden}: #{HIDDEN_FAULT}" if hidden
    found = []
    open = nil  # the block that is open: its quotes, what ends it, what it is, its line and its margin, if of C++
    tag = false # whether a line of a guide has begun with a <, or one of a header with a >, since the last blank line
    lines.each do |number, line, comment|
      tag = false if line.match?(/\A[ \t]*\z/)
      if open and (rest = unquote(line, open[:quotes]))
        # Doxygen goes on with a block in the next comment, with the code
        # between them (Codex, round 13)
        raise Malformed, "#{file}:#{number}: #{open[:what]} #{SPLIT_FAULT}" if comment != open[:in]

        inside << number
        raise Malformed, "#{file}:#{number}: #{INNER_FAULT}" if not guide and rest.match?(MARK) and
                                                                not rest.match?(open[:last])
        if rest.match?(open[:last])
          raise Malformed, "#{file}:#{number}: #{ALONE_FAULT}" if open[:comment] and not guide and
                                                                  not rest.match?(ENDED)
          raise Malformed, "#{file}:#{number}: #{INNER_FAULT}" if open[:comment] and not guide and
                                                                  rest.match?(MARK)

          open = nil
        elsif open[:margin]
          raise Malformed, "#{file}:#{number}: #{GOES_ON_FAULT}" if rest.match?(GOES_ON)
          raise Malformed, "#{file}:#{number}: #{LINE_FAULT}" if rest.match?(LINE_MARK)
          raise Malformed, "#{file}:#{number}: #{LONG_RAW_FAULT}" if rest.match?(LONG_RAW)
          raise Malformed, "#{file}:#{number}: #{END_FAULT}" if open[:fence] and not guide and rest.include?('*/')

          found.last.code << rest.sub(/\A[ \t]{0,#{open[:margin]}}/, '') << "\n"
        end
        next
      end
      # if one was, it is of a guide, and its quote ends, and a block with it;
      # a comment does not, and GitHub hides all that follows it
      raise Malformed, "#{file}:#{open[:line]}: #{open[:what]} that does not end" if open and open[:comment]

      tag = true if not guide and line.match?(QUOTED)
      raise Malformed, "#{file}:#{number}: #{QUOTED_FAULT}" if tag and not guide and line.match?(/<!--|#{MARK}/)

      open = nil
      quotes = 0
      while (mark = BEGIN_QUOTE.match(line))
        line = mark.post_match
        quotes += 1
      end
      raise Malformed, "#{file}:#{number}: #{ALONE_FAULT}" if not guide and line.include?('<!--') and
                                                              not line.match?(ALONE)
      if line.match?(COMMENT)
        raise Malformed, "#{file}:#{number}: #{TAG_FAULT}" if tag
        raise Malformed, "#{file}:#{number}: #{INNER_FAULT}" if not guide and line.match?(MARK)

        open = { quotes: quotes, line: number, last: /-->/, what: 'a comment of HTML', comment: true,
                 in: comment } unless line.include?('-->')
        next
      end
      raise Malformed, "#{file}:#{number}: #{HTML_BLOCK_FAULT}" if guide and line.match?(HTML_BLOCK)

      tag = true if guide and line.match?(TAG)
      mark = OPEN.match(line)
      raise Malformed, "#{file}:#{number}: a @code with more in its line, which Doxygen takes as code" if
        mark.nil? and not guide and line.match?(COMMAND)
      raise Malformed, "#{file}:#{number}: #{FENCE_FAULT}" if not guide and line.match?(/`{3}|~{3}/) and
                                                              not line.match?(FENCE)
      next unless mark

      fence = mark[2]
      next if fence.nil? ? guide : (fence.start_with?('`') and mark[3].include?('`'))  # not a mark, in Markdown
      raise Malformed, "#{file}:#{number}: #{TAG_FAULT}" if tag

      kind = fence ? mark[3].split.first.to_s : mark[4].to_s
      message = 'the language of a fence has a \\ or an &, as GitHub reads an escape or an entity'
      raise Malformed, "#{file}:#{number}: #{message}" if kind.match?(/[\\&]/)
      longer = "#{fence[0]}*" if fence and guide  # Doxygen ends a block with the same fence, and not with a longer one
      last = fence ? /[ \t]{0,#{mark[1].size + 3}}#{fence}#{longer}/ : /[ \t]*[@\\]endcode/
      open = { quotes: quotes, line: number, last: /\A#{last}\s*\z/, what: 'a block of code', in: comment }
      next unless kind.match?(CPP) or (kind.empty? and not guide)

      open[:margin] = mark[1].size
      open[:fence] = fence
      found << Example.new(file, number + 1, +'')
    end
    raise Malformed, "#{file}:#{open[:line]}: #{open[:what]} that does not end" if open

    found
  end

  # The line without `quotes` marks of quotes, or nil if it has fewer: its
  # quote, and what is in it, ends
  def unquote(line, quotes)
    quotes.times { line = QUOTE.match(line)&.post_match or return nil }
    line
  end

  # The lines of the comments of a header as Doxygen reads them, each with
  # its number and that of its comment: without the mark that opens a
  # comment, // or /*, nor the */ that ends one, nor the *s that begin the
  # other lines of a /* comment, unless a name or a ( follows them, as in
  # *p = 1, which is code. In a // comment, a */ is text. What is out of a
  # comment is not there, as a literal of C++. The // comments of lines
  # that follow one another, each alone in its line, with only blank lines
  # between them, and all of Doxygen (/// or //!) or none, are one comment:
  # in a block of code of ///, Doxygen 1.9.8 shows a line of code, or a //
  # with its slashes, as a line of the block, and the gate would not. Their
  # blank lines are lines of it, empty, as Doxygen shows them in a block: a
  # raw string over one of them compiled without it (Codex, round 13)
  def comment_lines(text)
    id = 0
    run = nil # the kind and the end of the last comment, if a // alone in its line
    text.to_enum(:scan, TEXT).map { Regexp.last_match }.select { |m| m[0].start_with?('/') }.flat_map do |m|
      first = m.pre_match.count("\n") + 1
      # What is before it in its line: a /[^\n]*\z/ would try each place of
      # the text before it, which took minutes in the longest headers
      kind = m[0][%r{\A//[/!]?}]&.size if m.pre_match.rpartition("\n").last.strip.empty?
      between = text[run.last...m.begin(0)] if kind and run and run.first == kind
      joined = (between and between.strip.empty?)
      id += 1 unless joined
      run = kind && [kind, m.end(0)]
      blank = joined ? (first - between.count("\n") + 1...first).map { |number| [number, '', id] } : []
      lines = m[0].lines.each_with_index.map do |line, i|
        line = line.chomp
        line = line.delete_suffix('*/') if m[0].start_with?('/*')  # only its last line ends so
        [first + i, i.zero? ? line.sub(%r{\A/(?:/[/!]?|\*[*!]?)}, '') : line.sub(/\A[ \t]*\*++(?![\w(])/, ''), id]
      end
      blank + lines
    end
  end

  # What the gate says of a block of code or a comment of HTML of a header
  # that goes on in another comment, after its place and what it is:
  # Doxygen reads them in another way than the gate, as a block past a line
  # of code, and ends a comment of HTML with its comment (Doxygen 1.9.8)
  SPLIT_FAULT = 'that does not end in the comment where it begins, which Doxygen reads in another way'
  # A line of a header that begins with the > of a quote, also after the
  # marks of the items of lists that hold it. Doxygen 1.9.8 takes the last >
  # of a line for that of a quote only before a blank, and shows >int a; for
  # the code of a block of >@code, as it shows that of - > @code; it does not
  # end a block with its quote, takes a > more in a line of one for a deeper
  # quote, and shows the tag that ends a quote in the code of a block just
  # below it (Codex, rounds 13 to 15). So a block of a header, or a comment of
  # HTML, stops the gate below such a line up to a blank one, as in it
  QUOTED = /\A(?:#{ITEM})*[ \t]*>/
  # What the gate says of such a block or comment, after its place
  QUOTED_FAULT = 'a block of code or a comment of HTML in a quote, or below one with no blank line between them, ' \
                 'which Doxygen shows in another way'
  # A line of a header with a fence out of a block: alone in it, with up to
  # three spaces before it, and the letters of its language, or none, after
  # it. Doxygen 1.9.8 takes the letters for the language, and shows as code
  # what follows them, as the ++ of ```c++ or all of ``` cpp; it reads a
  # language in ```{.cpp}, which the gate skipped (Codex, round 15); and it
  # does not see a fence after the mark of an item of a list or after text,
  # whose end begins then a block with the text below it. Any other line
  # with a fence out of a block stops the gate
  FENCE = /\A {0,3}(?:`{3,}|~{3,})[A-Za-z]*[ \t]*\z/
  # What the gate says of such a line, after its place
  FENCE_FAULT = 'a fence that is not alone in its line with the letters of its language, or with none, which ' \
                'Doxygen reads in another way'
  # What the gate says of a line of a block of C++ of a fence of a header
  # with a */, which is there only in a comment of lines, after its place:
  # Doxygen 1.9.8 shows it as *&zwj;/, and not that of a @code
  END_FAULT = 'a */ in a fence of a comment of lines, which Doxygen shows with more in it: a @code may have it'
  # A line of a header with a comment of HTML alone in it: one whose <!--
  # begins it, after the marks of the items of lists that hold it and
  # blanks, and whose first --> ends it, if it is there. Doxygen hides up to
  # the next --> what follows a <!-- after text, and <!--> or <!--->, which
  # the gate read, and shows a @code after the --> of a comment, which the
  # gate skipped (Codex, round 14). Any other line of a header with a <!--
  # out of a block stops the gate, as does the last line of a comment whose
  # first --> does not end it (ENDED)
  ALONE = /\A(?:#{ITEM})*[ \t]*<!--(?!-?>)(?:(?!-->).)*(?:-->[ \t]*)?\z/
  # The last line of a comment of HTML that is alone in its lines
  ENDED = /\A(?:(?!-->).)*-->[ \t]*\z/
  # What the gate says of a comment of HTML of a header that is not alone in
  # its lines, after its place
  ALONE_FAULT = 'a comment of HTML that is not alone in its lines, or that begins with <!--> or <!--->, which ' \
                'Doxygen reads in another way'

  # Blanks and comments of one line, which are blanks in a directive: a
  # comment ends at its first */, as in C++
  BLANKS = %r{(?>[ \t]|/\*(?:[^*]|\*(?!/))*\*/)*}
  # A line of a block with a #line, or with a mark of a line, as # 1, also
  # with %: for the #. The gate numbers the lines of the ways of a block
  # with a #line of its own, and in the way of a body, the one below the
  # lines that stay above main overrides that of the block, so that a
  # branch of an #if on __LINE__ may change: such a program without the }
  # of its main passed, and a body that compiles failed (Codex, round 12).
  # Its blanks may be comments, which the compilers take as blanks too
  # (Codex, round 13): of one line, as in #/**/line 1, or one that begins
  # above it and ends before its #, as in */ #line 1, where all before a */
  # may be a comment, as a /* b */ #line 1 is under a /* (Codex, round 14):
  # the gate does not tell whether one begins above it, and stops on a
  # #line after a */ in a literal or after a // too. A # that a comment that
  # goes on in the next line follows, as #/*, may hide one. A line that goes
  # on with a \ stops the gate by itself (GOES_ON)
  LINE_MARK = %r{\A(?:.*\*/)?#{BLANKS}(?:#|%:)#{BLANKS}(?:line\b|\d|/\*(?!.*\*/))}
  # What the gate says of such a line, after its place
  LINE_FAULT = 'a #line, or a mark of a line as # 1, which the #line of the gate would override, ' \
               'or a # whose comment may hide one'
  # A raw string that does not end in its line, also in a comment or in a
  # literal, as R"(a, or with a " in its delimiter, which the gate does not
  # read, as R""(a. A reader may have its lines with other blanks before
  # them than the gate: GitHub takes a tab before a line as up to four
  # spaces, and Doxygen keeps the blanks of a line of a block past those of
  # the line with the fewest, which changed what a raw string over two
  # lines of a header has (Codex, round 14). A line of a block with one
  # stops the gate
  LONG_RAW = /\b(?:u8|[uUL])?R"([^()\\\s]{0,16})\((?!.*\)\1")/
  # What the gate says of such a line, after its place
  LONG_RAW_FAULT = 'a raw string that does not end in its line, whose lines a reader may have with other blanks'

  # What opens a block in a comment of a header: a @code, a \code or a fence
  MARK = /#{COMMAND}|`{3}|~{3}/
  # What the gate says of a MARK of a header in a comment of HTML, or in a
  # line of a block but for the one that ends it, after its place. Doxygen
  # 1.9.8 reads no Markdown in a <pre>, nor Markdown or HTML in a
  # @verbatim, a \verbatim, a @latexonly or a @dot: a fence with a /* or a
  # <!-- there opened, for the gate only, a block or a comment that hid a
  # @code below it, which Doxygen shows (round 15)
  INNER_FAULT = 'a @code, a \\code or a fence in a block or in a comment of HTML, which Doxygen may read as ' \
                'one, as in a <pre> or a @verbatim'
  # What the gate says of a header with such a mark out of its comments, after
  # its place
  HIDDEN_FAULT = 'a @code or a fence out of the comments that the gate reads: in code or in a literal, or in a ' \
                 'comment that the gate does not see as the compilers do'

  # The number of the line of the first MARK of a header that is in none of
  # the comments that the gate reads, or nil: one in code or in a literal,
  # or in a comment that the gate does not see as the compilers and Doxygen
  # do, as below a raw string whose delimiter has a ", as R""(x)"", or an
  # #include with a // in its brackets, as <a//b.H>. So the gate loses no
  # example of a header that Doxygen shows (Codex, round 11)
  def hidden_mark(text)
    comments = text.to_enum(:scan, TEXT).map { Regexp.last_match }.select { |m| m[0].start_with?('/') }
                   .map { |m| m.begin(0)...m.end(0) }
    at = text.to_enum(:scan, MARK).map { Regexp.last_match.begin(0) }
             .find { |place| comments.none? { |comment| comment.cover?(place) } }
    text[0, at].count("\n") + 1 if at
  end

  # The header that an example of its comments needs; nil for one of a guide
  def header_of(example)
    example.file if example.file.end_with?('.H')
  end

  # The directive that gives to the compiler a line of a file
  def line_directive(file, line)
    %(#line #{line} "#{file}"\n)
  end

  # A line that ends in a backslash, also with blanks after it, which GCC and
  # Clang join to the next one out of a raw string. An example with one
  # fails its file, also in a raw string, and so does a header of HEADERS
  # with one: the gate does not read them as the compilers do, as a raw
  # string whose R a \ parts from its quote, and Doxygen reads a comment ///
  # that goes on in another way than the gate
  GOES_ON = /\\[ \t]*\r?$/
  # What the gate says of a file with such a line, after its place
  GOES_ON_FAULT = 'a line that goes on in the next one, with a \\ at its end, which the gate does not read'

  # The comments and the literals of C++, in which a main() or a directive is
  # text: a raw string up to its delimiter. And the numbers, as 1'000, whose
  # ' begins no literal. What it reads has no line that goes on (GOES_ON)
  TEXT = %r{//[^\n]*|/\*.*?\*/|\b(?:u8|[uUL])?R"([^()\\\s"]{0,16})\(.*?\)\1"|
            "(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\\n])*'|(?<!\w)\d(?:'?\w)*}mx

  # The code with its comments, literals and numbers made blank, each of
  # their characters but the ends of lines a space: a comment still parts two
  # words, and each line stays where it was. And the lines that begin in a
  # comment or a literal
  def blank_text(code)
    inside = []
    blank = code.gsub(TEXT) do |text|
      line = Regexp.last_match.pre_match.count("\n")
      text.count("\n").times { |n| inside << line + n + 1 }
      text.gsub(/[^\n]/, ' ')
    end
    [blank, inside]
  end

  # What the way of a body has above its main, and below its }: a type that
  # it declares, and then asks for. Where the gate puts main in a comment,
  # a literal or a branch of an #if that is not compiled, as below a line
  # that it reads in another way than the compilers, the type is there
  # too, that way does not compile, and its } does not end the main of a
  # program that does not end it (Codex, round 11). The } follows the last
  # line of the block, as in the main of a reader: what the gate asked for
  # before it was the statement of an if, an else or a for that the block
  # does not end, and the #pragma GCC poison of a block could take a name
  # of it, which now has only names that C++ keeps for compilers (Codex,
  # round 12)
  OPENED = "struct __guide_body {};\n"
  CLOSED = "__guide_body __guide_check;\n"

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
  # is, with the main of the program (`entry`), and as the body of main(),
  # with OPENED above it and CLOSED below it. First goes the way that it
  # seems to be: a
  # program if a line begins with the definition of main(). One that does
  # not name main, out of its comments and literals, is only a body
  def ways(example)
    header = header_of(example)
    above = header ? "#include <iostream>\n#include <#{header}>\n#{USING}" : ''
    above += line_directive(example.file, example.line)
    code, inside = blank_text(example.code)
    lines = example.code.lines
    body = prologue_size(code.lines)
    body += 1 while inside.include?(body)  # main begins in no comment or literal
    rest = lines.drop(body).join
    ways = [above + example.code + entry(example), "#{above}#{lines.take(body).join}#{OPENED}int main()\n{\n" \
                                                   "#{line_directive(example.file, example.line + body)}#{rest}" \
                                                   "}\n#{CLOSED}"]
    return ways if code.match?(/^\s*(?:int|auto)\s+main\s*\(/)

    code.match?(/\bmain\b/) ? ways.reverse : ways.drop(1)
  end

  # What the way of an example as a program ends with, in the line where the
  # example begins: a declaration that names the main of the program, which
  # is not there if the main of the example is that of a class, as S::main.
  # The name of its namespace is one of those that C++ keeps for compilers,
  # which no example may have: it takes no name from the example, nor joins
  # a namespace without a name of the example, which may have a main of its
  # own. A macro main of the example goes before it, and a line with no end
  # ends above it
  def entry(example)
    "\n#undef main\n#{line_directive(example.file, example.line)}namespace __guide_entry { using ::main; }\n"
  end

  # The way of an example that is tried first
  def program(example)
    ways(example).first
  end

  # The units of the examples: one for those with the same code and the same
  # header, as the blocks that the two guides share, but for one that names
  # its place (PLACED), which is a unit in each place
  def example_units(examples)
    same_ones = examples.group_by do |example|
      placed = example.code.match?(PLACED)
      [example.code, header_of(example), ([example.file, example.line] if placed)]
    end
    same_ones.values.map do |same|
      first, other = ways(same.first)
      Unit.new(first, same.map { |e| "#{e.file}:#{e.line}" }, other)
    end
  end

  # The part of a name of a table that a using-declaration takes, without
  # arguments nor members, nor the blanks around it: Gen_Polynomial of
  # `Gen_Polynomial<C>` and of `Gen_Polynomial <C>`, and
  # CA::Dense_Cell_Storage of `CA::Dense_Cell_Storage::view()`. A :: before
  # it is the global namespace, as in `::Aleph::Thing`. It is nil if the text
  # is not a name, as `...`
  def name_of(text)
    parts = text.gsub(/<.*>|\(.*\)/, '').strip.delete_prefix('::').split('::')
    spaces = parts.take_while { |part| NAMESPACES.include?(part) }
    name = parts[spaces.size]
    (spaces - ['Aleph'] + [name]).join('::') if name&.match?(/\A[A-Za-z_]\w*\z/)
  end

  # What the name of a file has, but for its dots: letters, digits, _, - and
  # the ++ of C++ after a letter, as in stdc++. In any other place, a + is
  # an operator, as in p.H+q.H, ++p.H or i2++/q.H, which are no names of
  # files
  LETTER = /[\w-]|(?<=[A-Za-z])\+\+/

  # The headers of a cell of a table that has only headers, as `Dijkstra.H`,
  # `ca-c-api.h` or `ah_stdc++_utils.H`, each with a link of any kind or not,
  # and apart by commas, slashes or words, also by a comma and a word, as
  # [`a.H`](a.H), [`b.H`][b], [`c.H`], or `d.H` (Codex, round 11); nil for
  # any other cell
  def headers_of(cell)
    header = /`(?:\.|#{LETTER})+\.[Hh]`/
    word = /(?:and|or|y|o)\s+/
    plain = cell.gsub(/\[(#{header})\](?:\([^)]*\)|\[[^\]]*\])?/, '\1')
    plain.match?(/\A#{header}(?:(?:\s*,\s*#{word}|\s*[,\/&]\s*|\s+#{word}|\s+)#{header})*\z/) or return nil
    plain.scan(header).map { |name| name.delete('`') }
  end

  # The row of a table that parts its head from its body, as |---|:--:|.
  # Without a bar or a colon, as ---, it is the line below a heading
  DELIMITER = /\A\|?[ \t]*:?-+:?[ \t]*(?:\|[ \t]*:?-+:?[ \t]*)*\|?[ \t]*\z/
  # A line that begins another block of Markdown, which is not a row of a
  # table and ends one: a heading, a fence, a rule, an item of a list, a
  # comment of HTML, below which GitHub may begin another table, or, with
  # four spaces before it, code. A block of HTML of another kind that may
  # end in its line, as <?x?> or <pre>, stops the gate (HTML_BLOCK). Other
  # HTML is a row for the gate: GitHub shows as one a line that begins with
  # a tag that is not of a block, as <b>x</b> | y, which ended the table and
  # hid the rows below it (Codex, round 13), and ends the table with one of a
  # block, as <div> or a tag alone in its line, which goes on up to a blank
  # line, as the rows of the gate: they are rows that GitHub does not show,
  # which can only fail
  BLOCK = %r{\A(?:[ ]{4}|[ ]{0,3}(?:\t|\#{1,6}(?:[ \t]|\z)|`{3,}|~{3,}|([*_-])(?:[ \t]*\1){2,}[ \t]*\z|
             [*+-](?:[ \t]|\z)|\d{1,9}[.)](?:[ \t]|\z)|<!--))}x
  # The marks of the items of lists that begin a line, with their spaces
  ITEMS = /\A(?:[ ]{0,3}(?:[*+-]|\d{1,9}[.)])[ \t]+)+/

  # The cells of a row of a table, apart by the bars that are not escaped,
  # but for one that begins the row and one that ends it. A cell may be
  # empty, as the second one of | a | |
  def cells_of(row)
    row.strip.delete_prefix('|').delete_suffix('|').split(/(?<!\\)\|/, -1).map(&:strip)
  end

  # A span of code of Markdown: a run of backticks, what follows it and the
  # first run as long; or a run that ends none, which is text
  CODE = /(`+)(?!`)(.+?)(?<!`)\1(?!`)|`+/

  # A text with its spans of code as GitHub shows them, each between one
  # backtick, and without a space at each end if it has one at both and
  # more: ``a`` and `` a `` are `a`. A backtick that ends no span is text,
  # and goes, as one in a span: no name has it
  def code_spans(text)
    text.gsub(CODE) do
      code = Regexp.last_match(2) or next ''
      code = code[1..-2] if code.match?(/\A .*[^ ].* \z/)
      "`#{code.tr('`', ' ')}`"
    end
  end

  # The rows of the tables of a guide, as GitHub reads them, each with the
  # number of its line and the cells of the table: a line followed by a row
  # of dashes with a bar or a colon and as many cells, which is not a row,
  # and the lines that follow them, up to a blank one, one that begins
  # another block or one of another quote. A table may begin in an item of
  # a list, whose lines go below its text, or in a quote that begins in one.
  # A line in a block of code or in a comment of HTML is text
  def table_rows(file, text)
    inside = []
    examples(file, text, inside)
    inside = inside.to_h { |number| [number, true] }
    lines = text.each_line.with_index(1).map do |line, number|
      quotes = 0
      line = line.chomp
      while (mark = BEGIN_QUOTE.match(line))
        line = mark.post_match
        quotes += 1
      end
      [number, quotes, (line unless inside[number])]
    end
    rows = []
    i = 0
    while i < lines.size
      number, quotes, head = lines[i]
      _, below_quotes, below = lines[i + 1]
      i += 1
      next unless head and quotes == below_quotes

      margin = ITEMS.match(head).to_s.size
      head = head[margin..]
      below = in_item(below, margin)
      next unless below&.match?(/[|:]/) and below.match?(DELIMITER) and not head.match?(BLOCK) and
                  not below.match?(BLOCK) and (columns = cells_of(head).size) == cells_of(below).size

      rows << [number, head, columns]
      i += 1
      while i < lines.size and lines[i][1] == quotes and (row = in_item(lines[i][2], margin)) and
            row.match?(/\S/) and not row.match?(BLOCK)
        rows << [lines[i][0], row, columns]
        i += 1
      end
    end
    rows
  end

  # The text of a line of a table that begins at the column `margin`, as in
  # an item of a list, or nil if it is out of the item, if it is code, with
  # four columns more, or if there is no line. A tab goes on to the next
  # column that is a multiple of four
  def in_item(line, margin)
    blank = line.to_s[/\A[ \t]*/]
    column = blank.each_char.inject(0) { |at, char| char == "\t" ? at + 4 - (at % 4) : at + 1 }
    line[blank.size..] if line and column >= margin and column < margin + 4
  end

  # The names that the rows of the tables give to their headers: the file,
  # the line, the headers and the name. The cell of the names is the second
  # one, or the first one if the headers are not there. The cells that a row
  # has beyond those of its table are not shown, as on GitHub
  def table_names(file, text)
    table_rows(file, text).flat_map do |number, row, columns|
      cells = cells_of(row).first(columns).map { |cell| code_spans(cell) }
      at = cells.index { |cell| headers_of(cell) } or next []
      names = cells[at.zero? ? 1 : 0].to_s.scan(/`([^`]+)`/).flatten.filter_map { |name| name_of(name) }
      names.map { |name| [file, number, headers_of(cells[at]), name] }
    end
  end

  # The headers of the rows of the tables, those of each cell of headers
  # with its file and its line, whether its row has names or not
  def table_headers(file, text)
    table_rows(file, text).flat_map do |number, row, columns|
      cells_of(row).first(columns).filter_map { |cell| headers_of(code_spans(cell)) }
                   .map { |headers| [file, number, headers] }
    end
  end

  # The names of the tables whose headers are in the root of the tree, where
  # the compiler looks for them, and what is wrong with the others: a header
  # of a row that is not in the root, as one that is only in Examples or in
  # Tests, whose names the compiler would look for in another header with its
  # name, as one of the system, or in none (Codex, round 11). Each header of
  # each cell of headers of a row (`cells`) is looked for, whether the row
  # has names or not (Codex, round 12)
  def in_root(root, names, cells)
    astray = cells.flat_map { |_, _, headers| headers }.uniq.reject { |header| File.file?(File.join(root, header)) }
    kept = names.select { |_, _, headers, _| (headers & astray).empty? }
    faults = cells.flat_map do |file, line, headers|
      (headers & astray).map { |header| "#{file}:#{line}: the header #{header} of a table is not in the root of " \
                                        'the tree, where the compiler looks for it' }
    end
    [kept, faults.uniq]
  end

  # The units of the tables: one for each set of headers, which declare its
  # names. USING is for `::name` to find the names of Aleph too
  def table_units(names)
    names.group_by { |_, _, headers, _| headers }.map do |headers, rows|
      uses = rows.map { |file, line, _, name| "#{line_directive(file, line)}using ::#{name};\n" }
      Unit.new("#{headers.map { |header| "#include <#{header}>\n" }.join}#{USING}namespace guide\n" \
               "{\n#{uses.join}}\n", rows.map { |file, line, _, _| "#{file}:#{line}" }.uniq)
    end
  end

  # The headers and the examples that a guide names and that are not in the
  # tree: the names in spans of code, with the folders that they have, as
  # `Examples/x.cc`, `Examples/v2.1/x.cc` or `Examples//x.cc`, and their dots
  # and their ++, as `v2.x.H` or `ah_stdc++_utils.H`, of a header of C++ or
  # of C, as `ca-c-api.h`, or of a source, read in each line as it is and as
  # GitHub shows its spans, so that a span that goes on in the next line,
  # and pairs the backticks of the line in another way, hides none. A name
  # with a folder . or .. is not checked
  def missing_files(root, file, text)
    code = %r{`((?:(?!\.\.?/)(?:\.|#{LETTER})+/+)*(?:#{LETTER})+(?:\.(?:#{LETTER})+)*\.(?:H|h|cc|C))`}
    text.each_line.with_index(1).flat_map do |line, number|
      (line.scan(code) | code_spans(line).scan(code)).flatten.filter_map do |name|
        next if %w[. Examples Tests].any? { |dir| File.file?(File.join(root, dir, name)) }

        "#{file}:#{number}: there is no file #{name}"
      end
    end
  end

  # What the compiler says of a source, and whether it took it. What it says
  # is read as bytes, as Clang quotes a line of the source: no encoding that
  # Ruby is given, as with -E UTF-8:US-ASCII, converts it
  def compile(source, options, *action, libraries: [])
    flags = Shellwords.split(ENV.fetch('CXXFLAGS', ''))
    output, status = Open3.capture2e(COMPILER_ENV, options[:cxx], '-std=c++20', "-I#{options[:root]}", *flags,
                                     *action, '-x', 'c++', '-', *libraries, stdin_data: source, binmode: true)
    [output.force_encoding(Encoding::UTF_8), status]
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
  # whether it did not end in `seconds`. Then it and its group are asked to
  # end, and killed GRACE seconds later. When the program ends, what it
  # leaves in its group is killed, and the pipe is read no longer than GRACE
  # seconds more: no process can keep the gate waiting. If the gate stops
  # first, as with ^C, the program and its group are killed too. The path of
  # the program is one argument, whatever it has, as spaces.
  #
  # The group is that of an anchor, a process that the gate waits for only
  # after its last signal to the group: until then, no other group can have
  # its number, as that of a program that the gate has waited for could. An
  # error between the start of the program and its waiter kills the program
  # and its group too, but does not take its status: the gate, which takes
  # no such error, ends with it
  def run(program, dir, seconds)
    reader, writer = IO.pipe
    anchor = Process.spawn('sleep', (seconds + (2 * GRACE) + 1).to_s, pgroup: true, in: File::NULL,
                                                                     %i[out err] => File::NULL)
    pid = Process.spawn([program, program], chdir: dir, in: File::NULL, %i[out err] => writer, pgroup: anchor)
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
      stop('TERM', anchor, pid, waiter)
      stop('KILL', anchor, pid, waiter) unless waiter.join(GRACE)
    end
    status = waiter.value
    send_signal('KILL', -anchor)  # what the program leaves, which may hold the pipe
    reader.close unless written.join(GRACE)
    [written.value.force_encoding('UTF-8').scrub('?'), status, late]
  ensure
    if anchor  # also if the gate stops before the program, or before its group
      stop('KILL', anchor, pid, waiter)
      Process.wait(anchor)
    end
    [reader, writer].each { |end_| end_.close unless end_.nil? or end_.closed? }
  end

  # Sends a signal to the group of `anchor`, and to the program `pid` if it
  # left the group and `waiter` has not taken its status: then, the pid may
  # be of another process. When the gate stops, `waiter` may be gone first,
  # without the status, or not be there yet, as `pid`
  def stop(signal, anchor, pid, waiter)
    send_signal(signal, -anchor)
    return unless pid and (waiter.nil? or waiter.alive? or waiter.value.nil?)

    group = group_of(pid)
    send_signal(signal, pid) unless group.nil? or group == anchor
  end

  # The group of processes of `pid`, or nil if it is not there
  def group_of(pid)
    Process.getpgid(pid)
  rescue Errno::ESRCH
    nil
  end

  # Sends a signal to a process, or to a group as -pid, if it is still there
  def send_signal(signal, target)
    Process.kill(signal, target)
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

  # The text of a file that the gate reads, without the mark of the order of
  # its bytes (BOM) at its beginning, which GitHub drops; Malformed if it
  # cannot be read, is not UTF-8, or has a CR without a LF after it, a NUL, a
  # VT or a FF: GitHub ends a line with a CR, and does not end a block with a
  # fence that a VT or a FF follows, which are blanks for Ruby; and GCC and
  # Clang may join a line to the next one through a \ and a CR, a NUL or a
  # LF and a CR. It is read as bytes: no encoding that Ruby is given, as
  # with -E UTF-8:US-ASCII, converts it
  def text_of(root, file)
    text = File.binread(File.join(root, file)).force_encoding(Encoding::UTF_8)
    raise Malformed, "#{file}: it is not UTF-8" unless text.valid_encoding?
    raise Malformed, "#{file}: it has a CR without a LF after it, a NUL, a VT or a FF" if
      text.match?(/\r(?!\n)|[\0\v\f]/)

    text.delete_prefix("\uFEFF")
  rescue SystemCallError => e
    raise Malformed, "#{file}: it cannot be read: #{e.message.sub(/ @ .*/m, '')}"
  end

  # The gate: prints what it found and returns whether it passes
  def main(argv)
    $stdout.binmode  # what it prints goes as it is too
    options = parse(argv)
    faults = []
    texts = (GUIDES + HEADERS).each_with_object({}) do |file, read|
      read[file] = text_of(options[:root], file)
    rescue Malformed => e
      faults << e.message
    end
    guides = texts.slice(*GUIDES)
    blocks = []
    names = []
    cells = []
    texts.each do |file, text|
      blocks.concat(examples(file, text))
      names.concat(table_names(file, text)) if guides.key?(file)
      cells.concat(table_headers(file, text)) if guides.key?(file)
    rescue Malformed => e
      faults << e.message
    end
    units = example_units(blocks)
    names, astray = in_root(options[:root], names, cells)
    faults.concat(astray)
    tables = table_units(names)

    faults.concat(guides.flat_map { |file, text| missing_files(options[:root], file, text) })
    in_parallel(units, options[:jobs]) { |unit| fault(unit, options) }.each do |unit, found|
      found.each { |text| faults << "#{unit.places.join(', ')}: the example #{text}" }
    end
    in_parallel(tables, options[:jobs]) { |unit| unknown_names(unit, options) }.each do |unit, found|
      found.each { |text| faults << "a table names what its header does not have (#{unit.places.join(', ')}): #{text}" }
    end

    done = options[:run] ? 'compiled and run' : 'compiled'
    puts "guides: #{blocks.size} examples, #{units.size} different, #{done} with #{options[:cxx]}; " \
         "#{names.size} names of #{names.flat_map { |_, _, headers, _| headers }.uniq.size} headers"
    faults.sort.each { |text| puts "[fail] #{text}" }
    puts '[ok] the examples of the guides compile, and the names of their tables exist' if faults.empty?
    faults.empty?
  end
end

exit(GuideExamples.main(ARGV) ? 0 : 1) if $PROGRAM_NAME == __FILE__
