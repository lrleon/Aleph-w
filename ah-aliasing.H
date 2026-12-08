
/*
                          Aleph_w

  Data structures & Algorithms
  version 2.0.0b
  https://github.com/lrleon/Aleph-w

  This file is part of Aleph-w library

  Copyright (c) 2002-2026 Leandro Rabindranath Leon

  Permission is hereby granted, free of charge, to any person obtaining a copy
  of this software and associated documentation files (the "Software"), to deal
  in the Software without restriction, including without limitation the rights
  to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
  copies of the Software, and to permit persons to whom the Software is
  furnished to do so, subject to the following conditions:

  The above copyright notice and this permission notice shall be included in all
  copies or substantial portions of the Software.

  THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
  IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
  FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
  AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
  LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
  OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
  SOFTWARE.
*/

/** @file ah-aliasing.H
 *  @brief `ALEPH_MAY_ALIAS`: types whose accesses the compiler must not
 *         reason about by type.
 *
 *  With `-fstrict-aliasing`, which GCC turns on from `-O2` and Clang from
 *  `-O1`, the compiler assumes that two accesses through lvalues of
 *  unrelated types touch different objects, and it reorders or removes
 *  loads and stores accordingly. Two pointer types to different classes
 *  are unrelated types.
 *
 *  The links of the lists of Aleph-w (`Slinknc`, `Slink`, `Slink_Nc` and
 *  `Dlink`) store pointers to the link class, and the nodes built on them
 *  (`Snodenc<T>`, `Snode<T>`, `Snode_Nc<T>` and `Dnode<T>`) give access to
 *  those same pointers, by reference, as pointers to the node. `BinHeap`
 *  does the same with the parent link of its nodes. Such an access reads or
 *  writes a "pointer to link" through an lvalue of type "pointer to node",
 *  which is what the compiler assumes that a program does not do.
 *
 *  `ALEPH_MAY_ALIAS` marks the types through which those accesses are made,
 *  so that the compiler assumes, as it does for `char`, that they can touch
 *  an object of any type. It is the attribute `may_alias` of GCC and Clang,
 *  an extension: the C++ standard still leaves those accesses undefined.
 *
 *  @ingroup Utilities
 *  @author Leandro Rabindranath Leon
 */

#ifndef AH_ALIASING_H
#define AH_ALIASING_H

/** @brief Exempts a type from the type-based alias analysis of the compiler.
 *
 *  It goes after the name of an alias declaration:
 *
 *  @code
 *  struct Link { Link * next; };
 *
 *  template <typename T> struct Node : Link
 *  {
 *    using Link_Alias ALEPH_MAY_ALIAS = Node *;
 *
 *    Link_Alias & get_next() noexcept
 *    {
 *      return reinterpret_cast<Link_Alias &>(next);
 *    }
 *    T data;
 *  };
 *  @endcode
 *
 *  Every access through a reference or a pointer to the alias may touch an
 *  object of any type.
 *
 *  For the language, the alias and the type that it names are the same
 *  type: the mark stays on an expression only while its type is written
 *  with the alias. `auto`, `decltype(auto)` and the deduction of a template
 *  argument drop it, so a reference declared with them is again a common
 *  one:
 *
 *  @code
 *  Node<int>::Link_Alias & a = p->get_next(); // keeps the mark
 *  decltype(p->get_next()) b = p->get_next(); // keeps the mark
 *  auto & c = p->get_next();                  // drops the mark
 *  Node<int> *& d = p->get_next();            // drops the mark
 *  std::swap(p->get_next(), q->get_next());   // drops the mark inside
 *  @endcode
 *
 *  The same holds for the parameter of a function that takes the pointer
 *  by reference, const or not, as `std::swap()` above and the comparison
 *  macros of the test frameworks do: inside the function it is a common
 *  reference. Such a function is given a copy of the pointer, and two
 *  links are exchanged through a third pointer:
 *
 *  @code
 *  Node<int> * next = p->get_next(); // reads the link here, with the mark
 *  EXPECT_EQ(next, q);               // and compares the copy
 *  @endcode
 *
 *  It expands to `[[gnu::may_alias]]` with GCC and with Clang (also as
 *  `clang-cl`), and to nothing with other compilers. MSVC does no
 *  type-based alias analysis, so it needs no mark.
 *
 *  @ingroup Utilities
 */
# if defined(__GNUC__) || defined(__clang__)
#   define ALEPH_MAY_ALIAS [[gnu::may_alias]]
# else
#   define ALEPH_MAY_ALIAS
# endif

#endif // AH_ALIASING_H
