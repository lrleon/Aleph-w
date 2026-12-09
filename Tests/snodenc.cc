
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



/**
 * @file snodenc.cc
 * @brief Tests for Snodenc
 */
# include <string>
# include <utility>

# include <gtest/gtest.h>

# include <htlist.H>

using namespace testing;
using namespace Aleph;

// An explicit instantiation compiles every non-template member, including
// those that no test calls; otherwise an ill-formed one goes unnoticed.
template class Aleph::Snodenc<int>;
template class Aleph::Snodenc<std::string>;

template <class Node>
concept Has_Get_First = requires (Node & node) { node.get_first(); };

static_assert(Has_Get_First<Snodenc<int>>);
// The result allows changing the link, so a constant node must not give it
static_assert(not Has_Get_First<const Snodenc<int>>);
static_assert(noexcept(std::declval<Snodenc<int> &>().get_first()));

// The node after `node`, by value. The macros of GoogleTest take their
// arguments by reference, and a reference to the result of get_next() that
// is not declared with Link_Alias does not carry its mark (ah-aliasing.H):
// the link is read here, and the macro compares a copy
template <class Node>
Node * next_of(Node & node) { return node.get_next(); }

// The same for get_first()
template <class Node>
Node * first_of(Node & node) { return node.get_first(); }

struct List_of_5_nodes : public Test
{
  Snodenc<int> list;
  List_of_5_nodes()
  {
    list.insert(new Snodenc<int>(5));
    list.insert(new Snodenc<int>(4));
    list.insert(new Snodenc<int>(3));
    list.insert(new Snodenc<int>(2));
    list.insert(new Snodenc<int>(1));
  }
  ~List_of_5_nodes()
  {
    delete list.remove_next();
    delete list.remove_next();
    delete list.remove_next();
    delete list.remove_next();
    delete list.remove_next();
  }
};

TEST(Snodenc, conversion_from_slinknc)
{
  {
    Snodenc<int> node = 10;
    Slinknc * ptr = &node;
    ASSERT_EQ(ptr->to_snodenc<int>(), &node);
    ASSERT_EQ(ptr->to_data<int>(), 10);
  }

  {
    const Snodenc<int> node = 10;
    const Slinknc * ptr = &node;
    ASSERT_EQ(ptr->to_snodenc<int>(), &node);
    ASSERT_EQ(ptr->to_data<int>(), 10);
  }
}

TEST_F(List_of_5_nodes, Basic_operations)
{
  ASSERT_EQ(list.get_next()->get_data(), 1);

  int i = 1;
  for (Snodenc<int>::Iterator it = list; it.has_curr(); it.next())
    {
      auto ptr = static_cast<Snodenc<int>*>(it.get_curr());
      EXPECT_EQ(ptr->get_data(), i++);
    }

  auto ptr = list.remove_first();
  EXPECT_EQ(ptr->get_data(), 1);
  EXPECT_TRUE(ptr->is_empty());
  list.insert(ptr);
  EXPECT_EQ(list.get_next()->get_data(), 1);
}

TEST(Snodenc, get_first_of_a_lone_node_is_null)
{
  Snodenc<int> list;
  EXPECT_EQ(first_of(list), nullptr);
}

TEST(Snodenc, get_first_returns_the_following_node)
{
  Snodenc<std::string> list, a("a"), b("b");

  list.insert(&a);
  EXPECT_EQ(first_of(list), &a);
  EXPECT_EQ(first_of(a), nullptr);

  list.insert(&b);
  EXPECT_EQ(first_of(list), &b);
  EXPECT_EQ(list.get_first()->get_data(), "b");
  EXPECT_EQ(first_of(b), &a);

  EXPECT_EQ(list.remove_first(), &b);
  EXPECT_EQ(first_of(list), &a);
  EXPECT_EQ(first_of(b), nullptr);

  EXPECT_EQ(list.remove_first(), &a);
  EXPECT_EQ(first_of(list), nullptr);
}

TEST(Snodenc, get_first_is_a_reference_to_the_link)
{
  Snodenc<int> list, a(1);
  ASSERT_EQ(&list.get_first(), &list.get_next());

  list.get_first() = &a;
  EXPECT_EQ(next_of(list), &a);
  EXPECT_FALSE(list.is_empty());

  list.get_first() = nullptr;
  EXPECT_TRUE(list.is_empty());
}
