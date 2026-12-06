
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
 * @file dnode.cc
 * @brief Tests for Dnode
 */
# include <gtest/gtest.h>

# include <cstring>
# include <new>

# include <tpl_dnode.H>

using namespace testing;
using namespace Aleph;

// The item of a node built by default, as the header of a list, is T():
// for a scalar it was left indeterminate, and reading it, even to copy it,
// was undefined behavior. The node is built over memory with a pattern,
// which its item must not keep
TEST(Dnode, default_item_is_value_initialized)
{
  alignas(Dnode<long>) unsigned char buf[sizeof(Dnode<long>)];
  std::memset(buf, 0x5a, sizeof(buf));
  // p is the object that the placement new above builds
  // cppcheck-suppress legacyUninitvar
  auto * p = ::new (static_cast<void *>(buf)) Dnode<long>;
  EXPECT_EQ(p->get_data(), 0);
  EXPECT_TRUE(p->is_empty());
  p->~Dnode<long>();

  Dnode<double *> q;
  EXPECT_EQ(q.get_data(), nullptr);
}

TEST(Dnode, conversion_from_slinknc)
{
  {
    Dnode<int> node = 10;
    Dlink * ptr = &node;
    EXPECT_EQ(ptr->to_dnode<int>(), &node);
    EXPECT_EQ(ptr->to_data<int>(), 10);
  }

  {
    const Dnode<int> node = 10;
    const Dlink * ptr = &node;
    EXPECT_EQ(ptr->to_dnode<int>(), &node);
    EXPECT_EQ(ptr->to_data<int>(), 10);
  }
}

struct List_of_5_nodes : public Test
{
  Dnode<int> list;
  List_of_5_nodes()
  {
    list.insert(new Dnode<int>(5));
    list.insert(new Dnode<int>(4));
    list.insert(new Dnode<int>(3));
    list.insert(new Dnode<int>(2));
    list.insert(new Dnode<int>(1));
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

TEST_F(List_of_5_nodes, Basic_operations)
{
  EXPECT_EQ(list.get_next()->get_data(), 1);
  EXPECT_EQ(list.get_prev()->get_data(), 5);

  int i = 1;
  for (Dnode<int>::Iterator it = list; it.has_curr(); it.next(), ++i)
    EXPECT_EQ(it.get_curr()->to_data<int>(), i);

  auto ptr = list.remove_first();
  EXPECT_EQ(ptr->get_data(), 1);
  EXPECT_TRUE(ptr->is_empty());
  list.insert(ptr);
  EXPECT_EQ(list.get_next()->get_data(), 1);
}
