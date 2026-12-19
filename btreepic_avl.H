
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


/** @file btreepic_avl.H
 *  @brief AVL tree visualization utilities.
 *
 *  Provides preorder traversal and utilities for generating
 *  visual representations of AVL trees.
 *
 *  @ingroup Trees
 *  @author Leandro Rabindranath León
 */

# include <cstdint>
# include <fstream>
# include <tpl_avl.H>


/** @brief Writes the address of each node of a tree, in preorder.

    It writes `start-prefix` when it is built, what goes with each node that it
    is called with, and an empty line when it is destroyed.
*/
    template <class Node>
struct Preorder_Nodes
{
  /// The file where it writes.
  std::ofstream & output;

  /// @brief Writes the head `start-prefix` in `out`.
  /// @param[in] out the file, which must outlive this object.
  Preorder_Nodes(std::ofstream & out) 
     : output(out)
  {
    output << "start-prefix ";
  }

  /// Ends the line and leaves an empty one.
  ~Preorder_Nodes()
  {
    output << std::endl
	   << std::endl;
  }

  /// @brief Writes the address of a node, as a number.
  /// @param[in] p the node.
  void operator () (Node * p)
  {
    output << reinterpret_cast<std::uintptr_t>(p) << " ";
  }
};

/** @brief Writes the address of each node of a tree, in inorder.

    It writes `start-infix` when it is built, what goes with each node that it
    is called with, and an empty line when it is destroyed.
*/
    template <class Node>
struct Inorder_Nodes
{
  /// The file where it writes.
  std::ofstream & output;

  /// @brief Writes the head `start-infix` in `out`.
  /// @param[in] out the file, which must outlive this object.
  Inorder_Nodes(std::ofstream & out) : output(out) 
  {
    output << "start-infix ";
  }

  /// Ends the line and leaves an empty one.
  ~Inorder_Nodes()
  {
    output << std::endl
	   << std::endl;
  }

  /// @brief Writes the address of a node, as a number.
  /// @param[in] p the node.
  void operator () (Node * p)
  {
    output << reinterpret_cast<std::uintptr_t>(p) << " ";
  }
};

/** @brief Writes the key of each node of a tree, in inorder.

    It writes `start-key` when it is built, what goes with each node that it
    is called with, and an empty line when it is destroyed.
*/
    template <class Node, class Key>
struct Inorder_Keys
{
  /// The file where it writes.
  std::ofstream & output;

  /// @brief Writes the head `start-key` in `out`.
  /// @param[in] out the file, which must outlive this object.
  Inorder_Keys(std::ofstream & out) : output(out) 
  {
    output << "start-key ";
  }

  /// Ends the line and leaves an empty one.
  ~Inorder_Keys()
  {
    output << std::endl
	   << std::endl;
  }

  /// @brief Writes the key of a node.
  /// @param[in] p the node.
  void operator () (Node * p)
  {
    output << Key () (KEY(p)) << " ";
  }
};

/** @brief Writes the balance factor of each node of an AVL tree, in inorder.

    It writes `start-aux` when it is built, what goes with each node that it
    is called with, and an empty line when it is destroyed.
*/
    template <class Node>
struct Inorder_Diff
{
  /// The file where it writes.
  std::ofstream & output;

  /// @brief Writes the head `start-aux` in `out`.
  /// @param[in] out the file, which must outlive this object.
  Inorder_Diff(std::ofstream & out) : output(out) 
  {
    output << "start-aux ";
  }

  /// Ends the line and leaves an empty one.
  ~Inorder_Diff()
  {
    output << std::endl
	   << std::endl;
  }

  /// @brief Writes the balance factor of a node.
  /// @param[in] p the node.
  void operator () (Node * p)
  {
    output << (int) DIFF(p) << " ";
  }
};



/** @brief Writes an AVL tree in the format of the files of `btreepic`.

    It writes the address of each node, as a number, in preorder and in
    inorder, then the balance factors, and then the keys, these two in
    inorder.

    @tparam Node the node of the tree.
    @tparam Key_To_Text a class whose objects give the text of a key, called
    with it.
    @param[in] root the root of the tree; if it is `nullptr`, only the heads
    are written.
    @param[in] output the file.
*/
    template <class Node, class Key_To_Text>
void avl_to_btreepic(Node * root, std::ofstream & output)
{
  {
    Preorder_Nodes<Node> preorder (output);
    For_Each_Preorder<Node> () (root, preorder);
  }

  {
    Inorder_Nodes<Node> inorder (output);

    For_Each_In_Order<Node> () (root, inorder);
  }

  {
    Inorder_Diff<Node> diffs (output);
    For_Each_In_Order<Node> () (root, diffs);
  }

  {
    Inorder_Keys<Node, Key_To_Text> inorder (output);
    For_Each_In_Order<Node> () (root, inorder);
  }
}

