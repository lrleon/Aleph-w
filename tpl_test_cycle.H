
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


/** @file tpl_test_cycle.H
 *  @brief Cycle detection in graphs.
 *  @ingroup Graphs
 *  @author Leandro Rabindranath León
 */

# ifndef TPL_TEST_CYCLE_H
# define TPL_TEST_CYCLE_H

# include <ah-graph-concepts.H>

# include <tpl_dfs_stack.H>
# include <tpl_graph.H>
# include <ah-errors.H>

namespace Aleph {

/** @brief Test whether a given node is in a cycle.
 *
 * The `Test_For_Cycle` class performs a depth-first search starting from a
 * specified source node to detect whether there exists any path that returns
 * to that source, forming a cycle.
 *
 * This is a *single-source* cycle detection algorithm. It only checks for
 * cycles that contain the specified node. If the node is not part of any
 * cycle, the algorithm returns `false`, even if the graph contains cycles
 * elsewhere.
 *
 * ## Algorithm:
 *
 * The algorithm uses depth-first traversal with the following logic:
 * 1. Mark all outgoing arcs from the source node
 * 2. For each unmarked adjacent node, explore its paths in depth
 * 3. If any path returns to the source node, a cycle is detected
 * 4. Uses the `Test_Cycle` control bit to mark visited nodes and arcs
 *
 * ## Complexity:
 *
 * - **Time:** O(V + E), for all the nodes and the arcs of the graph: the
 *   search takes only those reachable from the source node, but the
 *   `Test_Cycle` bit is cleared in all of them first.
 * - **Space:** O(V) for the stack of the search in the worst case; the
 *   search does not recurse, so that a long path does not overflow the
 *   call stack.
 *
 * ## Usage example:
 *
 * @code
 * Graph g;
 * auto n1 = g.insert_node(1);
 * auto n2 = g.insert_node(2);
 * auto n3 = g.insert_node(3);
 * g.insert_arc(n1, n2);
 * g.insert_arc(n2, n3);
 *
 * Test_For_Cycle<Graph> cycle_test;
 * assert(!cycle_test(g, n1)); // No cycle yet
 *
 * g.insert_arc(n3, n1); // Create triangle
 * assert(cycle_test(g, n1));  // Cycle detected
 * @endcode
 *
 * @warning This algorithm modifies the `Test_Cycle` control bit on all
 *          visited nodes and arcs. If you need this bit for other purposes,
 *          save and restore it, or use a different algorithm.
 *
 * @note For undirected graphs, the algorithm correctly handles bidirectional
 *       edges by marking arcs as visited. This prevents false detection of
 *       trivial 2-cycles (e.g., going from A to B and back via the same edge).
 *
 * @tparam GT Graph type (must satisfy Aleph graph concept).
 * @tparam SA Arc filter type (default: `Dft_Show_Arc<GT>`).
 *
 * @see test_for_cycle() Free function alternative in tpl_graph_utils.H
 * @see has_cycle() To check if *any* cycle exists in the graph
 * @see is_graph_acyclique() To verify the entire graph is acyclic
 *
 * @ingroup Graphs
 */
template <AlephGraph GT, ArcFilter<GT> SA = Dft_Show_Arc<GT>> 
class Test_For_Cycle
{
  mutable typename GT::Node * src = nullptr;
  SA sa;

  // DFS helper to detect if a path from curr returns to src. A path can
  // have as many nodes as the graph, too many for recursion, so that the
  // search keeps its own stack; the order of the visits is that of a
  // recursion.
  bool test_cycle(typename GT::Node * curr) const
  {
    // Base case: found a path back to source -> cycle detected
    if (src == curr) 
      return true;

    // Already visited this node in current DFS -> no cycle via this path
    if (IS_NODE_VISITED(curr, Test_Cycle)) 
      return false;

    // Mark current node as visited
    NODE_BITS(curr).set_bit(Test_Cycle, true);

    // Explore the arcs not visited, which it marks. The node being visited
    // keeps its iterator in here until it visits a node; then it waits in
    // frames, where it goes on when it comes back. here is optional, so
    // that the frame of each node is built in its place: a frame keeps the
    // filter, which may not be assignable.
    using Frame = Dfs_Arc_Frame<Node_Arc_Iterator<GT, SA>>;
    Dfs_Stack<Frame> frames;
    std::optional<Frame> here(std::in_place, curr, sa);
    while (true)
      {
        if (auto tgt = here->template next_target<Test_Cycle>(src))
          { // the iterator stays on the arc to tgt, as in a recursion
            if (tgt == src)
              return true;

            NODE_BITS(tgt).set_bit(Test_Cycle, true);
            frames.push(std::move(*here));
            here.emplace(tgt, sa);
            continue;
          }

        while (true) // back to the nodes that wait
          {
            if (frames.is_empty())
              return false; // all paths from curr explored without finding src

            Frame & f = frames.top();
            f.next_arc(); // past the arc to the node that was visited
            if (auto tgt = f.template next_target<Test_Cycle>(src))
              {
                if (tgt == src)
                  return true;

                NODE_BITS(tgt).set_bit(Test_Cycle, true);
                here.emplace(tgt, sa);
                break;
              }
            frames.pop();
          }
      }
  }  

  // Main algorithm entry point
  bool test_cycle(const GT & g, typename GT::Node * s) const
  {
    ah_invalid_argument_if(s == nullptr)
      << "Test_For_Cycle: source node cannot be null";

    src = s;

    // Reset control bits for a fresh traversal
    g.reset_bit_nodes(Test_Cycle);
    g.reset_bit_arcs(Test_Cycle);

    // Explore all arcs adjacent to source node
    for (Node_Arc_Iterator<GT, SA> it(src, sa); it.has_curr(); it.next_ne())
      {
        typename GT::Arc * arc = it.get_current_arc_ne();
        
        // Skip already-visited arcs (shouldn't happen in first iteration)
        if (IS_ARC_VISITED(arc, Test_Cycle)) 
          continue;

        // Mark arc as visited
        ARC_BITS(arc).set_bit(Test_Cycle, true);

        // Check if target node leads back to source
        if (test_cycle(it.get_tgt_node()))
          return true;
      }

    // All paths explored without finding a cycle
    return false;
  }

public:

  /** @brief Construct a cycle tester with optional arc filter.
   *
   * @param arc_filter Arc filter to control which arcs are traversed
   *        (default: show all arcs).
   */
  Test_For_Cycle(SA arc_filter = SA()) : sa(arc_filter) { /* empty */ }

  /** @brief Test whether the given source node is in a cycle.
   *
   * Performs a depth-first search starting from `src_node` to detect whether
   * there exists any path that returns to `src_node`, forming a cycle.
   *
   * @param[in] g Graph to search (not modified, but control bits are used).
   * @param[in] src_node Source node to start the search from.
   *
   * @return `true` if a cycle that contains `src_node` is found, and not if
   *         one is only reachable from it;
   *         `false` otherwise.
   *
   * @throw std::invalid_argument if `src_node` is `nullptr`.
   *
   * @note This algorithm only verifies the *existence* of a cycle that
   *       contains `src_node`. It does not return the cycle itself or any
   *       information about its composition.
   *
   * @note The algorithm uses the `Test_Cycle` control bit on both nodes and
   *       arcs. These bits are reset at the beginning of the algorithm.
   *
   * @note The search does not recurse, so that a path as long as the
   *       graph does not overflow the call stack.
   */
  bool operator () (const GT & g, typename GT::Node * src_node) const
  {
    return this->test_cycle(g, src_node);
  }
};

} // end namespace Aleph


# endif //  TPL_TEST_CYCLE_H
