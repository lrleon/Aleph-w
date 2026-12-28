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
 * @file btreepic_avl_test.cc
 * @brief Tests of btreepic_avl.H: the text of an AVL tree for btreepic.
 */

#include <gtest/gtest.h>

#include <btreepic_avl.H> // it must compile by itself

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <sstream>
#include <string>

#include <tpl_array.H>

using namespace Aleph;

namespace
{
  using Tree = Avl_Tree<int>;
  using Node = Tree::Node;

  struct Key_To_Text
  {
    std::string operator()(const int key) const { return "k" + std::to_string(key); }
  };

  // The line of the text that begins with a word, with its items
  template <typename Item>
  Array<Item> line_of(const std::string & text, const std::string & word)
  {
    Array<Item> items;
    std::istringstream lines(text);
    for (std::string line; std::getline(lines, line); )
      {
        std::istringstream in(line);
        std::string first;
        if (not (in >> first) or first != word)
          continue;
        for (Item item; in >> item; )
          items.append(item);
      }
    return items;
  }

  std::string text_of(Node *root)
  {
    const auto path = std::filesystem::temp_directory_path()
                      / ("btreepic_avl_test_" + std::to_string(reinterpret_cast<std::uintptr_t>(root)) + ".txt");
    {
      std::ofstream out(path);
      avl_to_btreepic<Node, Key_To_Text>(root, out);
    }
    std::ostringstream text;
    text << std::ifstream(path).rdbuf();
    std::filesystem::remove(path);
    return text.str();
  }
}

// Each node is written as its address, the same one in the two orders, and
// whole: a long, which has 32 bits on 64-bit Windows, cut it
TEST(BtreepicAvl, WritesTheAddressOfEachNode)
{
  Tree tree;
  Array<Node *> nodes;
  for (const int key : {2, 1, 4, 3})
    {
      nodes.append(new Node(key));
      tree.insert(nodes.get_last());
    }

  const auto address = [&nodes](const size_t i)
  { return reinterpret_cast<std::uintptr_t>(nodes(i)); };

  const std::string text = text_of(tree.getRoot());

  // The tree is 2 with 1 at its left and 4 at its right, and 3 under 4
  const Array<std::uintptr_t> prefix = line_of<std::uintptr_t>(text, "start-prefix");
  ASSERT_EQ(prefix.size(), 4u) << text;
  EXPECT_EQ(prefix(0), address(0));
  EXPECT_EQ(prefix(1), address(1));
  EXPECT_EQ(prefix(2), address(2));
  EXPECT_EQ(prefix(3), address(3));

  const Array<std::uintptr_t> infix = line_of<std::uintptr_t>(text, "start-infix");
  ASSERT_EQ(infix.size(), 4u) << text;
  EXPECT_EQ(infix(0), address(1));
  EXPECT_EQ(infix(1), address(0));
  EXPECT_EQ(infix(2), address(3));
  EXPECT_EQ(infix(3), address(2));

  const Array<int> balance = line_of<int>(text, "start-aux");
  ASSERT_EQ(balance.size(), 4u) << text;
  EXPECT_EQ(balance(0), 0);
  EXPECT_EQ(balance(1), 1);
  EXPECT_EQ(balance(2), 0);
  EXPECT_EQ(balance(3), -1);

  const Array<std::string> keys = line_of<std::string>(text, "start-key");
  ASSERT_EQ(keys.size(), 4u) << text;
  EXPECT_EQ(keys(0), "k1");
  EXPECT_EQ(keys(3), "k4");

  destroyRec(tree.getRoot());
}
