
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


/** @file random_tree.H
 *  @brief Random tree generation.
 *
 *  This file provides the RandTree class for generating uniformly random
 *  trees with n nodes. Uses the recursive bijection between binary trees
 *  and general trees for generation.
 *
 *  ## Algorithm
 *
 *  The algorithm generates random binary trees by:
 *  1. Choosing a random inorder position i for the root (0 to n-1)
 *  2. Recursively building left subtree with i nodes
 *  3. Recursively building right subtree with n-i-1 nodes
 *  4. Converting binary tree to general tree
 *
 *  This produces uniformly distributed random trees. The positions come
 *  from a Gsl_Compatible_Rng, which gives the numbers of the
 *  `gsl_rng_mt19937` of GSL: a seed gives the tree that it gave when they
 *  came from GSL.
 *
 *  ## Usage Example
 *
 *  ```cpp
 *  #include <random_tree.H>
 *
 *  RandTree<int> gen(42);  // Seed = 42
 *  Tree_Node<int>* tree = gen(100);  // Generate tree with 100 nodes
 *
 *  // ... use tree ...
 *
 *  destroy_tree(tree);  // Clean up
 *  ```
 *
 *  @see tpl_tree_node.H General tree node
 *  @see tpl_binNode.H Binary tree node
 *  @see random_graph.H Random graph generation
 *
 *  @ingroup Trees
 *  @author Leandro Rabindranath León
 */

#ifndef RANDOM_TREE_H
#define RANDOM_TREE_H

# include <memory>
# include <tpl_tree_node.H>
# include <tpl_binNodeUtils.H>

# include <ah-errors.H>
# include <ah-random.H>

using namespace Aleph;

/**
 * @brief Generator for uniformly random trees.
 *
 * Uses a Gsl_Compatible_Rng, the Mersenne Twister (MT19937) with the
 * numbers of GSL, to create uniformly distributed random trees with a
 * specified number of nodes.
 *
 * @tparam T Type of data stored in tree nodes (not used for generation)
 *
 * ## Complexity
 *
 * - Time: O(n) expected for n nodes
 * - Space: O(n) for the tree structure
 *
 * @par Example
 * @code
 * // Create generator with specific seed for reproducibility
 * RandTree<std::string> gen(12345);
 *
 * // Generate random tree with 50 nodes
 * Tree_Node<std::string>* root = gen(50);
 *
 * // Tree structure is random but deterministic for same seed
 * @endcode
 *
 * @ingroup Trees
 *  @author Leandro Rabindranath León
 */
template <typename T>
class RandTree
{
  Gsl_Compatible_Rng_Owner r;  ///< The generator, in dynamic memory

  /**
   * @brief Recursively generate random binary tree.
   *
   * @param n Number of nodes in the subtree
   * @return Root of the generated subtree, or nullptr if n=0
   */
  BinNode<T> * random(size_t n)
  {
    if (n == 0)
      return nullptr;

    // inorder position of the root (random choice)
    const size_t i = r->uniform_int(static_cast<unsigned long>(n)); // long-interop: uniform_int() takes one
    BinNode<T> * root = new BinNode<T>();
    LLINK(root) = random(i);
    RLINK(root) = random(n - i - 1);
    return root;
  }

public:

  /**
   * @brief Construct generator with specified seed.
   *
   * @param seed Random seed for reproducibility
   * @throw std::bad_alloc if there is not enough memory for the generator
   */
  RandTree(unsigned long seed) : r(seed % Gsl_Compatible_Rng::max())
  {
    // empty
  }

  /**
   * @brief Construct generator with time-based seed.
   *
   * Uses current time as seed for non-reproducible random trees.
   */
  RandTree() : RandTree(time(nullptr)) {}

  /**
   * @brief Not copyable: a copy compiled, and both freed the same
   * generator.
   */
  RandTree(const RandTree &) = delete;

  /// Not assignable, as it is not copyable.
  RandTree & operator = (const RandTree &) = delete;

  /**
   * @brief Generate a random tree with n nodes.
   *
   * @param n Number of nodes in the tree (must be > 0)
   * @return Pointer to root of newly allocated tree
   *
   * @pre n > 0
   * @throw std::domain_error if `n` is greater than 2^32, the most nodes
   * among which the generator can choose a root
   * @note Caller is responsible for freeing the returned tree
   *
   * @par Example
   * @code
   * RandTree<int> gen(42);
   * Tree_Node<int>* tree = gen(100);
   * // ... use tree ...
   * destroy_tree(tree);  // Don't forget to clean up!
   * @endcode
   */
  Tree_Node<T> * operator () (size_t n)
  {
    assert(n != 0);
    ah_domain_error_if(n - 1 > Gsl_Compatible_Rng::max())
      << "RandTree: " << n << " nodes are more than 2^32";

    BinNode<T> * l = random(n - 1); // only left side
    BinNode<T> broot;
    broot.getL() = l;
    Tree_Node<T> * root = new Tree_Node<T>;
    bin_to_tree(&broot, root);
    destroyRec(l);
    return root;
  }
};




#endif
