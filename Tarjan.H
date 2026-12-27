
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

/** @file Tarjan.H
 *  @brief Tarjan's algorithm for strongly connected components.
 *
 *  This file implements Tarjan's algorithm for finding strongly connected
 *  components (SCCs) in directed graphs. An SCC is a maximal subset of
 *  vertices where every vertex is reachable from every other vertex.
 *
 *  ## Algorithm Overview
 *
 *  Tarjan's algorithm uses a single DFS traversal with a stack to identify
 *  SCCs. Each node is assigned:
 *  - **index**: Order of first visit
 *  - **lowlink**: Lowest index reachable from subtree
 *
 *  When lowlink[v] == index[v], v is the root of an SCC.
 *
 *  ## Key Features
 *
 *  - Single DFS pass (optimal)
 *  - Returns SCCs in reverse topological order
 *  - Can build condensation graph (DAG of SCCs)
 *  - Detects cycles in digraphs
 *
 *  ## Complexity
 *
 *  | Operation | Time | Space |
 *  |-----------|------|-------|
 *  | Find all SCCs | O(V + E) | O(V) |
 *  | Build condensation | O(V + E) | O(V + E) |
 *
 *  ## Applications
 *
 *  - Detecting cycles in directed graphs
 *  - Computing 2-SAT satisfiability
 *  - Finding strongly connected components
 *  - Building DAG condensation for topological analysis
 *
 *  ## Usage Example
 *
 *  ```cpp
 *  List_Digraph<Node, Arc> g;
 *  // ... build digraph ...
 *
 *  DynList<DynList<Node*>> sccs;
 *  Tarjan_Connected_Components<decltype(g)> tarjan;
 *  tarjan.connected_components(g, sccs);
 *
 *  for (auto& scc : sccs) {
 *    std::cout << "SCC with " << scc.size() << " nodes\n";
 *  }
 *  ```
 *
 *  @see Kosaraju.H Alternative SCC algorithm (two DFS passes)
 *  @see topological_sort.H Topological ordering for DAGs
 *
 *  @ingroup Graphs
 *  @author Leandro Rabindranath León
 */

#ifndef TARJAN_H
#define TARJAN_H

# include <ah-graph-concepts.H>

# include <algorithm>
# include <cstddef>
# include <type_traits>

#include <tpl_dfs_stack.H>
#include <tpl_dynListStack.H>
#include <tpl_dynSetTree.H>
#include <htlist.H>
#include <tpl_graph_utils.H>
#include <tpl_find_path.H>
#include <ah-errors.H>

namespace Aleph {
/**
 * @class Tarjan_Connected_Components
 * @brief Computes strongly connected components (SCCs) in a directed graph
 *        using Tarjan's algorithm.
 *
 * This class implements Tarjan's algorithm for finding strongly connected
 * components in directed graphs. A strongly connected component is a maximal
 * set of vertices where every vertex is reachable from every other vertex in
 * the component.
 *
 * Tarjan's algorithm performs a single depth-first traversal to identify all
 * SCCs in O(V + E) time complexity, where V is the number of vertices and E
 * is the number of edges.
 *
 * @tparam GT The directed graph type (based on List_Graph or similar).
 * @tparam Itor The iterator template for traversing adjacent nodes/arcs.
 *              Defaults to Out_Iterator for outgoing arcs.
 * @tparam SA The arc filter class used by the internal iterator.
 *            Defaults to Dft_Show_Arc<GT> which shows all arcs.
 *
 * The class provides multiple overloaded methods for computing SCCs in
 * different output formats:
 * - As a list of subgraphs (mapped copies of original graph components)
 * - As a list of node lists (lightweight, no graph copying)
 * - As a list of component sizes (counts only)
 *
 * Additional functionality:
 * - Cycle detection: `has_cycle()`, `is_dag()`
 * - Cycle construction: `compute_cycle()`
 * - Strong connectivity testing: `test_connectivity()`
 *
 * Usage example:
 * @code
 * using GT = List_Digraph<Graph_Node<int>, Graph_Arc<int>>;
 * GT g;
 * // ... build graph ...
 *
 * Tarjan_Connected_Components<GT> tarjan;
 *
 * // Get SCCs as node lists
 * auto sccs = tarjan.connected_components(g);
 * for (auto & scc : sccs)
 *   {
 *     // Process each SCC
 *     for (auto node : scc)
 *       process(node);
 *   }
 *
 * // Check for cycles
 * if (tarjan.has_cycle(g))
 *   std::cout << "Graph contains a cycle" << '\n';
 * @endcode
 *
 * @note The algorithm uses node bits (Aleph::Min, Aleph::Depth_First) and
 *       node counters/cookies for bookkeeping during traversal.
 * @note The filter must not read the marks, the counters or the cookies of
 *       the nodes: all of them are cleared before it is asked, and what
 *       they held is lost. The method that gives the components as graphs
 *       asks it again while it maps the arcs, whose cookies it must not read
 *       either. See "What a filter may read" in ITERATOR_FILTERS.md.
 * @note The methods with an output list do not empty it: what they find goes
 *       after what it had. Those that return a list start with a new one.
 *
 * @warning This class is NOT thread-safe. Concurrent access to the same
 *          instance or to the same graph from multiple threads will result
 *          in undefined behavior.
 *
 * @see Compute_Cycle_In_Digraph
 * @ingroup Graphs
 * @author Leandro Rabindranath León (lrleon at ula dot ve)
 */
template <AlephGraph GT, template <typename, class> class Itor = Out_Iterator, ArcFilter<GT> SA = Dft_Show_Arc<GT>>
class Tarjan_Connected_Components
{
  SA sa_;

  GT *g_ptr_ = nullptr;

  DynListStack<typename GT::Node *> stack_;

  long df_count_ = 0;
  mutable size_t n_ = 0;  // number of nodes in the graph
  size_t num_blocks_ = 0; // that scc_by_blocks() built; blk_list.size() would count them

  Path<GT> *path_ptr_ = nullptr;

  // A node that waits in search() for the one that it visits, and the
  // next arc of it to look at.
  //
  // The functions that search() calls for each node or arc are inlined
  // with all that they call: GCC would leave out of line the iterators and
  // the stack, which then cost more than a recursion.
  struct Frame
  {
    typename GT::Node *v;
    Itor<GT, SA> it;

    [[gnu::always_inline]] ALEPH_FLATTEN
    Frame(typename GT::Node *p, const SA &sa) : v(p), it(p, sa) {}

    [[gnu::always_inline]] ALEPH_FLATTEN
    void next_arc() noexcept(noexcept(it.next_ne())) { it.next_ne(); }
  };

public:
  /// Tarjan instances should not be copied (they hold internal traversal state)
  Tarjan_Connected_Components(const Tarjan_Connected_Components &) = delete;

  Tarjan_Connected_Components &operator = (const Tarjan_Connected_Components &) = delete;

  /// Move is allowed
  Tarjan_Connected_Components(Tarjan_Connected_Components &&) = default;

  Tarjan_Connected_Components &operator = (Tarjan_Connected_Components &&) = default;

  /** Constructs a Tarjan algorithm instance for computing strongly connected components.

      @param[in] __sa Arc filter functor used by the internal iterator.
                      Defaults to Dft_Show_Arc<GT> which shows all arcs.
   */
  Tarjan_Connected_Components(SA __sa = SA())
    noexcept(std::is_nothrow_move_constructible_v<SA>) : sa_(std::move(__sa))
  { /* empty */
  }

private:
  /** @brief Functor to initialize node metadata for Tarjan traversal.
   *
   *  Resets all bits, counters (df), and sets low to -1 for each node.
   */
  struct Init_Tarjan_Node
  {
    void operator () (const GT &g, typename GT::Node *p) const noexcept
    {
      g.reset_bits(p);
      g.reset_counter(p);  // initialize df
      set_low<GT>(p, -1);  // initialize low
    }
  };

  /** @brief Check if a node is currently on the traversal stack.
   *  @param p The node to check.
   *  @return true if the node is on the stack, false otherwise.
   */
  static bool is_node_in_stack(typename GT::Node *p) noexcept
  {
    assert(p != nullptr);
    return IS_NODE_VISITED(p, Aleph::Min);
  }

  /** @brief Initialize a node and push it onto the traversal stack.
   *
   *  Sets the Min and Depth_First bits, assigns df and low values,
   *  and pushes the node onto the stack.
   *
   *  @param p The node to initialize and push.
   */
  [[gnu::always_inline]] ALEPH_FLATTEN
  void init_node_and_push_in_stack(typename GT::Node *p)
  {
    assert(not is_node_in_stack(p));

    stack_.push(p);
    NODE_BITS(p).set_bit(Aleph::Min, true);
    NODE_BITS(p).set_bit(Aleph::Depth_First, true);
    df<GT>(p) = df_count_++;
    set_low<GT>(p, df<GT>(p));
  }

  /** @brief Pop a node from the traversal stack.
   *  @return The popped node.
   */
  [[gnu::always_inline]] ALEPH_FLATTEN
  typename GT::Node *pop_from_stack()
  {
    auto ret = stack_.pop();
    NODE_BITS(ret).set_bit(Aleph::Min, false);

    return ret;
  }

  // Moves the iterator of f past the arcs of f.v whose targets were
  // visited, of which those still in the stack lower low(f.v), and gives the
  // target of the arc where it stops: a node not visited or, if Loops, f.v
  // itself for a loop. When the arcs of f.v are done, nullptr. low(f.v) is
  // stored once: a store in the loop could be to the iterator, which would
  // have to be read again.
  template <bool Loops>
  [[gnu::always_inline]] ALEPH_FLATTEN
  typename GT::Node *next_target(Frame &f) noexcept(noexcept(f.it.next_ne()))
  {
    auto v = f.v;
    auto g = g_ptr_;
    long v_low = low<GT>(v);
    typename GT::Node *next = nullptr;
    for (; f.it.has_curr(); f.it.next_ne())
      {
        auto w = g->get_tgt_node(dfs_curr(f.it));
        if constexpr (Loops)
          if (w == v)
            {
              next = w;
              break;
            }

        if (not IS_NODE_VISITED(w, Aleph::Depth_First))
          {
            next = w;
            break;
          }

        if (is_node_in_stack(w)) // if on stack ==> v was visited before w
          v_low = std::min(v_low, df<GT>(w));
      }
    set_low<GT>(v, v_low);
    return next;
  }

  /** @brief Depth-first search of Tarjan from root, with a stack of its own.

      A path can have as many nodes as the graph, too many for recursion,
      which keeps a frame of the call stack for each one. For each arc of
      the node v being visited, its target w is visited if it was not;
      otherwise, if w is still in the stack of the search, df(w) lowers
      low(v). When the search leaves v, finish(v) closes its component if
      low(v) == df(v), and the low that v had lowers that of the node from
      which v was visited. The order of the visits is that of a recursion.

      @param root The node from which to search, not visited yet.
      @param on_loop Called with v and the arc for an arc from v to v that
      the filter shows; if it returns true, the search stops.
      go_on_with_loops if no loop stops it.
      @param finish Called with v when the search leaves v; if it returns
      true, the search stops.
      @return true if on_loop() or finish() stopped the search.
   */
  template <class On_Loop, class Finish>
  bool search(typename GT::Node *root, On_Loop on_loop, Finish finish)
  {
    // a loop that does not stop the search lowers nothing: df(v) >= low(v)
    constexpr bool loops = not std::is_null_pointer_v<On_Loop>;

    // The node being visited keeps its iterator in here until it visits a
    // node; then it waits in frames, where it goes on when it comes back.
    // here is optional, so that the frame of each node is built in its
    // place: a frame keeps the filter, which may not be assignable. The
    // stack is of this search, so that a search that stops early leaves no
    // frame, and the object keeps no room, as a member would.
    Dfs_Stack<Frame> frames;
    init_node_and_push_in_stack(root);
    std::optional<Frame> here(std::in_place, root, sa_);
    while (true)
      {
        auto w = next_target<loops>(*here);
        if constexpr (loops)
          if (w == here->v)
            {
              if (on_loop(w, dfs_curr(here->it)))
                return true;
              here->next_arc();
              continue;
            }

        if (w != nullptr) // the iterator stays on the arc to w, as in a recursion
          {
            frames.push(std::move(*here));
            init_node_and_push_in_stack(w);
            here.emplace(w, sa_);
            continue;
          }

        // here->v is done; finish() may reuse the cookie that holds its low
        long v_low = low<GT>(here->v);
        if (finish(here->v))
          return true;

        while (true) // back to the nodes that wait
          {
            if (frames.is_empty())
              return false;

            Frame &f = frames.top(); // the node from which the last one was visited
            set_low<GT>(f.v, std::min(low<GT>(f.v), v_low));
            do
              {
                f.next_arc(); // past the arc to that node, or past a loop
                w = next_target<loops>(f);
                if constexpr (loops)
                  if (w == f.v and on_loop(w, dfs_curr(f.it)))
                    return true;
              }
            while (loops and w == f.v);

            if (w != nullptr)
              {
                init_node_and_push_in_stack(w);
                here.emplace(w, sa_);
                break;
              }

            v_low = low<GT>(f.v);
            auto v = f.v;
            frames.pop();
            if (finish(v))
              return true;
          }
      }
  }

  // on_loop of search() when no loop stops it
  static constexpr std::nullptr_t go_on_with_loops = nullptr;

  /** @brief Depth-first search that finds SCCs and builds mapped subgraphs.
   *
   *  For each SCC found, creates a mapped copy subgraph and appends
   *  it to block_list.
   *
   *  @param root The node from which to search.
   *  @param[out] blk_list block list where the SCCs will be put
   */
  void scc_by_blocks(typename GT::Node *root, DynList<GT> &blk_list)
  {
    search(root, go_on_with_loops, [this, &blk_list](typename GT::Node *v)
      {
        if (low<GT>(v) == df<GT>(v)) // first visited node of the block?
          pop_block(v, blk_list);
        return false;
      });
  }

  // Pops from the stack the block whose first visited node is v, and
  // appends to blk_list a mapped copy of its nodes. Out of line, as the
  // other work done once per block, so that search() stays small.
  [[gnu::noinline]] void pop_block(typename GT::Node *v, DynList<GT> &blk_list)
  {
    const size_t blk_idx = num_blocks_++;
    GT &blk = blk_list.append(GT());

    while (true)  // remove block from stack until v is removed
      {
        auto p = pop_from_stack();
        auto q = insert_copy_of_node(blk, p);
        *q = *p;  // copy node content
        NODE_COOKIE(p) = NODE_COOKIE(q) = nullptr;
        GT::map_nodes(p, q);
        NODE_COUNTER(p) = NODE_COUNTER(q) = static_cast<long>(blk_idx);
        if (p == v)
          break;
      }
  }

  // What scc_by_lists() does when search() leaves the node v: if v is the
  // first visited node of its block, it pops the block out of the stack
  // into a new list of blks. A class, so that its call is inline: search()
  // makes it for each node, and Clang left a lambda out of line.
  struct Pop_Block_To_List
  {
    Tarjan_Connected_Components *tarjan;
    DynList<DynList<typename GT::Node *>> *blks;

    [[gnu::always_inline]] bool operator () (typename GT::Node *v) const
    {
      if (low<GT>(v) == df<GT>(v))  // first visited node of the block?
        {                           // yes pop out block nodes that are on stack
          auto &l = blks->append(DynList<typename GT::Node *>());
          while (true)  // remove block from stack until reaching v
            {
              auto p = tarjan->pop_from_stack();
              l.append(p);
              if (p == v)
                break;
            }
        }
      return false;
    }
  };

  /** @brief Depth-first search that finds SCCs and collects their nodes.
   *
   *  For each SCC found, collects the node pointers into a list
   *  and appends it to blks.
   *
   *  @param root The node from which to search.
   *  @param blks block list where the SCC node lists will be put
   */
  void scc_by_lists(typename GT::Node *root, DynList<DynList<typename GT::Node *>> &blks)
  {
    search(root, go_on_with_loops, Pop_Block_To_List{this, &blks});
  }

  /** @brief Depth-first search that finds SCCs and counts their sizes.
   *
   *  For each SCC found, counts the number of nodes and appends
   *  the count to sizes.
   *
   *  @param root The node from which to search.
   *  @param sizes list of block sizes in number of nodes
   */
  void scc_by_len(typename GT::Node *root, DynList<size_t> &sizes)
  {
    search(root, go_on_with_loops, [this, &sizes](typename GT::Node *v)
      {
        if (low<GT>(v) == df<GT>(v))  // first visited node of the block?
          {                           // yes, pop out block nodes that are on the stack
            size_t count = 0;
            while (true)  // remove block from the stack until reaching v
              {
                auto p = pop_from_stack();
                ++count;

                if (p == v)
                  break;
              }
            sizes.append(count);
          }
        return false;
      });
  }

  /** @brief Initialize internal state for a Tarjan traversal.
   *
   *  Resets node metadata, clears the stack, and stores a pointer
   *  to the graph.
   *
   *  @param g The graph to traverse.
   *
   *  @note Uses const_cast internally because the algorithm modifies
   *        node metadata (bits, counters, cookies) but not the graph
   *        structure itself.
   */
  void init_tarjan(const GT &g)
  {
    Operate_On_Nodes<GT, Init_Tarjan_Node>()(g);  // initialize bits, df and low
    df_count_ = 0;                                 // visitor counter
    stack_.empty();
    n_ = g.get_num_nodes();

    g_ptr_ = &const_cast<GT &>(g);
  }

  /** @brief Depth-first search that detects a cycle reachable from root.
   *
   *  Detects cycles including self-loops (cycles of length 1) and
   *  strongly connected components with 2+ nodes.
   *
   *  @param root The node from which to search.
   *  @return true if a cycle is found, false otherwise.
   */
  bool has_cycle(typename GT::Node *root)
  {
    return search(root, // a loop is a cycle
                  [](typename GT::Node *, typename GT::Arc *) { return true; },
                  [this](typename GT::Node *v)
                  {
                    if (low<GT>(v) != df<GT>(v))  // not the first node of its block
                      return false;

                    size_t count = 0; // of the nodes of the block
                    while (true)
                      {
                        ++count;
                        if (pop_from_stack() == v)
                          break;
                      }

                    return count >= 2;  // if count >= 2 ==> there is a cycle
                  });
  }

  /** @brief Build a cycle path from a strongly connected block.
   *
   *  Takes a mapped strongly connected subgraph and constructs the
   *  cycle path in path_ptr using the node mapping table. The block
   *  holds only the arcs that the filter shows, so it is searched
   *  without the filter, which may tell the arcs of the graph by their
   *  addresses, and through Out_Iterator, since Itor may serve only
   *  SA; the path goes back to the graph by its nodes, through the
   *  arcs that the filter shows.
   *
   *  @param block The strongly connected subgraph (mapped from original).
   *  @param table Bidirectional mapping between original and block nodes.
   */
  void build_path(const GT &block, DynMapAvlTree<typename GT::Node *, typename GT::Node *> &table)
  {
    // A path from the target of an arc back to its source, which the arc
    // closes into a cycle
    auto a = block.get_first_arc();
    auto start = block.get_tgt_node(a);
    auto end = block.get_src_node(a);
    assert(start != end);

    auto aux_path =
      Directed_Find_Path<GT, Out_Iterator, Dft_Show_Arc<GT>>(block).dfs(start, end);
    assert(not aux_path.is_empty());  // since it is connected it must be found

    // aux_path is about the mapped block. We need to translate it back
    // to the original graph using the mapping table.
    path_ptr_->empty();
    for (typename Path<GT>::Iterator i(aux_path); i.has_curr(); i.next_ne())
      append_through_shown_arc(table.find(i.get_current_node_ne()));
    append_through_shown_arc(path_ptr_->get_first_node());
  }

  // Appends p to path_ptr_ through the first arc from its last node to p
  // that the filter shows: by p alone, the path would take the first arc,
  // which the filter may hide. There is one, since the block of the path
  // has an arc between the copies of the two nodes
  void append_through_shown_arc(typename GT::Node *p)
  {
    if (path_ptr_->is_empty())
      {
        path_ptr_->init(p);
        return;
      }

    Itor<GT, SA> it(path_ptr_->get_last_node(), sa_);
    while (g_ptr_->get_tgt_node(dfs_curr(it)) != p)
      it.next_ne();
    path_ptr_->append_directed(dfs_curr(it));
  }

  /** @brief Depth-first search that finds a cycle reachable from root.
   *
   *  If a cycle is found (including self-loops), constructs it in path_ptr.
   *
   *  @param root The node from which to search.
   *  @return true if a cycle is found and stored in path_ptr, false otherwise.
   */
  bool build_cycle(typename GT::Node *root)
  {
    return search(root,
                  [this](typename GT::Node *v, typename GT::Arc *a)
                  { return build_loop(v, a); },
      [this](typename GT::Node *v)
      {
        if (low<GT>(v) != df<GT>(v))  // not the first visited node of the block?
          {
            assert(path_ptr_->is_empty());
            return false;
          }

        return pop_block_and_build_cycle(v);
      });
  }

  // Puts in path_ptr_ the loop a, from v to v: by its arc, and not by its
  // node, which would take the first loop of v, that the filter may hide
  [[gnu::noinline]] bool build_loop(typename GT::Node *v, typename GT::Arc *a)
  {
    path_ptr_->empty();
    path_ptr_->init(v);
    path_ptr_->append_directed(a);
    return true;
  }

  // Pops from the stack the block whose first visited node is v and, if it
  // has more than one node, puts in path_ptr_ a cycle of it
  [[gnu::noinline]] bool pop_block_and_build_cycle(typename GT::Node *v)
  {
    GT blk;  // auxiliary graph

    // g node mapping to blk (cookies are busy)
    DynMapAvlTree<typename GT::Node *, typename GT::Node *> table;

    // pop nodes from stack and insert them into auxiliary block
    while (true)  // pop the component and insert into blk
      {
        auto p = pop_from_stack();
        auto q = blk.insert_node();
        *q = *p;  // copy node content
        table.insert(q, p);
        table.insert(p, q);
        if (p == v)
          break;
      }

    if (blk.get_num_nodes() == 1)
      return false;  // single node without self-loop ==> no cycle

    // finish constructing the block with the arcs
    for (typename GT::Node_Iterator j(blk); j.has_curr(); j.next_ne())
      {
        auto bsrc = j.get_curr();
        auto gsrc = table.find(bsrc);

        // traverse the arcs of gsrc
        for (Itor<GT, SA> k(gsrc, sa_); k.has_curr(); k.next_ne())
          {
            auto ga = k.get_curr();
            auto gtgt = g_ptr_->get_tgt_node(ga);
            auto ptr = table.search(gtgt);
            if (ptr == nullptr)  // arc of the block?
              continue;

            auto ta = blk.insert_arc(bsrc, ptr->second);
            *ta = *ga;  // copy arc content
          }
      }

    build_path(blk, table);

    return true;
  }

  /** @brief Depth-first search that tests if the graph is strongly connected.
   *
   *  Returns true if and only if all nodes reached belong to the SCC of
   *  root. The search stops as soon as another SCC closes.
   *
   *  @param root The node from which to search.
   *  @return true if all visited nodes form one SCC, false otherwise.
   */
  bool is_connected(typename GT::Node *root)
  {
    return not search(root, go_on_with_loops, [this](typename GT::Node *v)
      {
        if (low<GT>(v) != df<GT>(v))  // not the first visited node of the block?
          return false;

        // pop nodes from stack until v is found; a block that does not
        // reach the bottom of the stack is not that of root
        while (pop_from_stack() != v)
          ;

        return not stack_.is_empty();
      });
  }

public:
  /** Computes the strongly connected components (SCCs) of a digraph.

      connected_components() runs Tarjan's algorithm on g and stores one
      mapped subdigraph per SCC in blk_list (both nodes and arcs are mapped
      back to g). Arcs that connect different SCCs are collected in arc_list.
      The number of blocks depends on the cyclic structure: an acyclic
      digraph yields one singleton block per node, while a single strongly
      connected digraph yields exactly one block.

      The algorithm performs a single depth-first search and marks progress
      with the Aleph::Depth_First and Aleph::Min node bits.

      The blocks and the arcs of g go after those that the lists may
      already hold, which do not change.

      @param[in] g the digraph whose SCCs are computed.
      @param[out] blk_list list of mapped subdigraphs, one per SCC of g.
      @param[out] arc_list arcs connecting distinct SCCs (inter-block arcs).
      @throw bad_alloc if there is not enough memory to build a block or
      insert into a list.
  */
  void connected_components(const GT &g, DynList<GT> &blk_list, DynList<typename GT::Arc *> &arc_list)
  {
    init_tarjan(g);

    const size_t held = blk_list.size(); // the blocks that it holds, which stay
    num_blocks_ = 0;
    for (typename GT::Node_Iterator it(g); df_count_ < n_; it.next_ne())
      if (auto v = it.get_curr(); not IS_NODE_VISITED(v, Aleph::Depth_First))
        scc_by_blocks(v, blk_list);

    assert(stack_.is_empty());

    // traverse each partial subgraph of g and add its arcs
    typename DynList<GT>::Iterator i(blk_list);
    for (size_t k = 0; k < held; ++k)
      i.next_ne();
    for (; i.has_curr(); i.next_ne())
      {  // traverse all nodes of the block
        GT &blk = i.get_curr();
        for (typename GT::Node_Iterator j(blk); j.has_curr(); j.next_ne())
          {
            auto bsrc = j.get_curr();
            auto gsrc = mapped_node<GT>(bsrc);

            // traverse arcs of gsrc
            for (Itor<GT, SA> k(gsrc, sa_); k.has_curr(); k.next_ne())
              {
                auto ga = k.get_curr();
                auto gtgt = g_ptr_->get_tgt_node(ga);
                if (NODE_COUNTER(gsrc) != NODE_COUNTER(gtgt))
                  {  // inter-block arc ==> add it to arc_list
                    arc_list.append(ga);
                    continue;
                  }

                // insert and map the arc in the sub-block
                auto btgt = mapped_node<GT>(gtgt);
                auto ba = blk.insert_arc(bsrc, btgt);
                *ba = *ga;  // copy arc content
                ARC_COOKIE(ga) = ARC_COOKIE(ba) = nullptr; // else it would compose with a former block
                GT::map_arcs(ga, ba);
              }
          }
      }
  }

  /** Computes the strongly connected components (SCCs) of a digraph.

      This overloaded version of connected_components() runs Tarjan's
      algorithm on g and stores each SCC as a list of node pointers in blks.

      Each inner list contains the nodes belonging to one strongly connected
      component.

      Use this function if you do not need mapped subgraph copies of the
      SCCs. Since mapping is avoided, this routine is faster and uses less
      memory than the subgraph overload; the trade-off is that it does not
      compute the arcs that interconnect the blocks.

      The algorithm performs a single depth-first search and marks progress
      with the Aleph::Depth_First and Aleph::Min node bits.

      @param[in] g the digraph whose SCCs are computed.
      @param[out] blks list of node lists; each inner list holds the nodes of
      one SCC.

      @throw bad_alloc if there is not enough memory to insert into the list.
  */
  void connected_components(const GT &g, DynList<DynList<typename GT::Node *>> &blks)
  {
    init_tarjan(g);
    for (typename GT::Node_Iterator it(g); df_count_ < n_; it.next_ne())
      if (auto v = it.get_curr(); not IS_NODE_VISITED(v, Aleph::Depth_First))
        scc_by_lists(v, blks);
  }

  [[nodiscard]] DynList<DynList<typename GT::Node *>> connected_components(const GT &g)
  {
    DynList<DynList<typename GT::Node *>> blks;
    connected_components(g, blks);
    return blks;
  }

  /** Returns the number of strongly connected components in the graph.

      This is a convenience method that computes SCCs and returns only
      the count, which is more efficient than getting the full list
      when only the count is needed.

      @param[in] g The directed graph.
      @return The number of strongly connected components.
      @throw bad_alloc if there is not enough memory.
   */
  [[nodiscard]] size_t num_connected_components(const GT &g)
  {
    DynList<size_t> sizes;
    connected_components(g, sizes);
    return sizes.size();
  }

  /** Computes the sizes of the strongly connected components (SCCs).

      This overloaded version of connected_components() runs Tarjan's
      algorithm on g and records the size (node count) of each SCC in blks.

      The algorithm performs a single depth-first search and marks progress
      with the Aleph::Depth_First and Aleph::Min node bits.

      @param[in] g the digraph whose SCCs are computed.
      @param[out] blks list of sizes; each entry is the node count of one SCC.

      @throw bad_alloc if there is not enough memory to insert into the list.
  */
  void connected_components(const GT &g, DynList<size_t> &blks)
  {
    init_tarjan(g);
    for (typename GT::Node_Iterator it(g); df_count_ < n_; it.next_ne())
      if (auto v = it.get_curr(); not IS_NODE_VISITED(v, Aleph::Depth_First))
        scc_by_len(v, blks);
  }

  /** \overload
   *
   *  Compute strongly connected components and return them as mapped subgraphs
   *  with bridges (arcs connecting different SCCs).
   *
   *  @param[in] g The directed graph.
   *  @param[out] blk_list List of strongly connected components as mapped subgraphs.
   *  @param[out] arc_list List of bridge arcs connecting different SCCs.
   */
  void operator () (const GT &g, DynList<GT> &blk_list, DynList<typename GT::Arc *> &arc_list)
  {
    connected_components(g, blk_list, arc_list);
  }

  /** \overload
   *
   *  Compute strongly connected components and return them as lists of nodes.
   *
   *  @param[in] g The directed graph.
   *  @param[out] blks List of strongly connected components, each as a list of nodes.
   */
  void operator () (const GT &g, DynList<DynList<typename GT::Node *>> &blks)
  {
    connected_components(g, blks);
  }

  DynList<DynList<typename GT::Node *>> operator () (const GT &g)
  {
    return connected_components(g);
  }

  /** \overload
   *
   *  Compute strongly connected components and return them as mapped subgraphs
   *  with bridges, using DynDlist containers.
   *
   *  @param[in] g The directed graph.
   *  @param[out] blk_list List of strongly connected components as mapped subgraphs.
   *  @param[out] arc_list List of bridge arcs connecting different SCCs.
   */
  void operator () (const GT &g, DynDlist<GT> &blk_list, DynDlist<typename GT::Arc *> &arc_list)
  {
    DynList<GT> blist;
    DynList<typename GT::Arc *> alist;
    connected_components(g, blist, alist);

    for (typename DynList<GT>::Iterator it(blist); it.has_curr(); it.next_ne())
      {
        GT &curr = it.get_curr();
        GT &block = blk_list.append(GT());
        curr.swap(block);
      }

    for (typename DynList<typename GT::Arc *>::Iterator it(alist); it.has_curr(); it.next_ne())
      arc_list.append(it.get_curr());
  }

  /** \overload
   *
   *  Compute strongly connected components and return them as lists of nodes,
   *  using DynDlist containers.
   *
   *  @param[in] g The directed graph.
   *  @param[out] blks List of strongly connected components, each as a list of nodes.
   */
  void operator () (const GT &g, DynDlist<DynDlist<typename GT::Node *>> &blks)
  {
    DynList<DynList<typename GT::Node *>> b;
    connected_components(g, b);

    for (typename DynList<DynList<typename GT::Node *>>::Iterator it(b); it.has_curr(); it.next_ne())
      {
        auto &tgt_list = blks.append(DynDlist<typename GT::Node *>());

        auto &blk = it.get_curr();
        while (not blk.is_empty())
          tgt_list.append(blk.remove_first());
      }
  }

  /** Determines whether the digraph contains at least one cycle.

      Uses Tarjan's algorithm to detect if the directed graph has any cycles.
      A directed graph has a cycle if there exists a path from a vertex back
      to itself.

      @param[in] g The directed graph to check for cycles.
      @return true if the graph contains at least one cycle, false otherwise.
      @throw bad_alloc if there is not enough memory.
      @see is_dag(), compute_cycle()
   */
  [[nodiscard]] bool has_cycle(const GT &g)
  {
    init_tarjan(g);
    for (typename GT::Node_Iterator it(g); df_count_ < n_; it.next_ne())
      if (auto v = it.get_curr(); not IS_NODE_VISITED(v, Aleph::Depth_First))
        if (has_cycle(v))
          return true;

    return false;
  }

  /** Determines whether the directed graph is acyclic (a DAG).

      A Directed Acyclic Graph (DAG) is a directed graph with no cycles.
      This method is equivalent to `!has_cycle(g)`.

      @param[in] g The directed graph to check.
      @return true if the graph is a DAG (has no cycles), false otherwise.
      @throw bad_alloc if there is not enough memory.
      @see has_cycle(), compute_cycle()
   */
  [[nodiscard]] bool is_dag(const GT &g)
  {
    return not has_cycle(g);
  }

  /** Finds and constructs a cycle in the digraph, if one exists.

      Uses Tarjan's algorithm to detect a cycle in the directed graph.
      If a cycle is found, it is stored in the provided path parameter.

      @param[in] g The directed graph to search for cycles.
      @param[out] path A Path object where the cycle will be stored if found.
                       The path will form a cycle (start node == end node).
                       If no cycle exists, path is emptied.
      @return true if a cycle was found and stored in path, false otherwise.
      @throw bad_alloc if there is not enough memory.
      @see has_cycle(), is_dag()
   */
  bool compute_cycle(const GT &g, Path<GT> &path)
  {
    init_tarjan(g);
    path_ptr_ = &path;
    path_ptr_->set_graph(g);

    for (typename GT::Node_Iterator it(g); df_count_ < n_; it.next_ne())
      if (auto v = it.get_curr(); not IS_NODE_VISITED(v, Aleph::Depth_First))  // p visited?
        if (build_cycle(v))
          return true;

    path.empty();
    return false;
  }

  /** Finds and constructs a cycle that a specific node reaches, if one exists.

      Uses Tarjan's algorithm starting from the specified source node to
      detect a cycle among the nodes that it reaches. If one is found,
      it is stored in the provided path parameter; it may not pass
      through the source node, even if this one is on a cycle.

      @param[in] g The directed graph to search for cycles.
      @param[in] src The source node from which to start the cycle search.
      @param[out] path A Path object where the cycle will be stored if found.
                       The path will form a cycle (start node == end node)
                       whose nodes src reaches.
                       If there is no such cycle, path is emptied.
      @return true if a cycle was found among the nodes that src reaches,
              false otherwise.
      @throw domain_error if src is null; path is then as it was.
      @throw bad_alloc if there is not enough memory.
      @see has_cycle(), compute_cycle(const GT &, Path<GT> &)
   */
  [[nodiscard]] bool compute_cycle(const GT &g, typename GT::Node *src, Path<GT> &path)
  {
    ah_domain_error_if(src == nullptr) << "compute_cycle: source node cannot be null";

    init_tarjan(g);
    path_ptr_ = &path;
    path_ptr_->set_graph(g);
    return build_cycle(src);
  }

  /** Tests whether the digraph is strongly connected.

      A directed graph is strongly connected if there is a path from every
      vertex to every other vertex. This method uses Tarjan's algorithm to
      determine strong connectivity.

      @param[in] g The directed graph to test.
      @return true if the graph is strongly connected, false otherwise.
      @throw bad_alloc if there is not enough memory.
      @see connected_components()
   */
  [[nodiscard]] bool test_connectivity(const GT &g)
  {
    init_tarjan(g);

    // In a strongly connected graph, a single DFS from any node should reach
    // all nodes. If we have to start from a second unvisited node, it means
    // the graph has multiple disconnected components.
    bool started = false;
    for (typename GT::Node_Iterator it(g); df_count_ < n_; it.next_ne())
      if (auto v = it.get_curr(); not IS_NODE_VISITED(v, Aleph::Depth_First))
        {
          if (started)  // Second DFS root → not strongly connected
            return false;
          started = true;
          if (not is_connected(v))
            return false;
        }

    assert(stack_.is_empty());

    return true;
  }

  /// @name Accessors
  /// @{

  /** Returns the arc filter used by this instance.
      @return Reference to the arc filter.
   */
  SA &get_filter() noexcept
  {
    return sa_;
  }

  /** Returns the arc filter used by this instance (const version).
      @return Const reference to the arc filter.
   */
  const SA &get_filter() const noexcept
  {
    return sa_;
  }

  /** Check if a computation has been performed.
      @return true if a graph has been processed, false otherwise.
   */
  [[nodiscard]] bool has_computation() const noexcept
  {
    return g_ptr_ != nullptr;
  }

  /** Get the graph of the last computation.
      @return Pointer to the graph, or nullptr if no computation done.
   */
  [[nodiscard]] GT *get_graph() const noexcept
  {
    return g_ptr_;
  }

  /// @}
};

/** Determines if a digraph contains a cycle and constructs it.

    Compute_Cycle_In_Digraph() takes a digraph g, determines if it
    contains a cycle, and if so, constructs a path containing the cycle
    in question.

    The class is based on Tarjan's algorithm.

    The function uses two type parameters:
    -# GT: the digraph class.
    -# SA: the arc filter used by the internal iterator.

    The class delegates to Tarjan_Connected_Components, which marks traversal
    progress with the Aleph::Depth_First and Aleph::Min node bits.

    @ingroup Graphs

    @note This class is intended for directed graphs. Behavior on undirected
          graphs is undefined.
*/
template <AlephGraph GT, template <typename, class> class Itor = Out_Iterator, ArcFilter<GT> SA = Dft_Show_Arc<GT>>
class Compute_Cycle_In_Digraph
{
  SA sa_;

public:
  /** Constructs a cycle computation instance with an arc filter.

      @param[in] __sa Arc filter functor.
                      Defaults to Dft_Show_Arc<GT>.
   */
  Compute_Cycle_In_Digraph(SA __sa = SA()) : sa_(std::move(__sa))
  { /* empty */
  }

  /** Invokes the computation of a cycle in a digraph.

      @param[in] g the graph on which to compute its blocks.
      @param[out] path path that defines the cycle. If the graph has none,
                       path is emptied.
      @return true if the graph contains a cycle; false otherwise.
      @throw bad_alloc if there is not enough memory.
  */
  [[nodiscard]] bool operator () (const GT &g, Path<GT> &path) const
  {
    Tarjan_Connected_Components<GT, Itor, SA> tarjan(sa_);

    return tarjan.compute_cycle(g, path);
  }

  /** Computes and returns a cycle in the digraph.

      @param[in] g The graph to search for cycles.
      @return A Path containing the cycle if found, empty path otherwise.
      @throw bad_alloc if there is not enough memory.
   */
  [[nodiscard]] Path<GT> operator () (const GT &g) const
  {
    Path<GT> ret(g);
    Tarjan_Connected_Components<GT, Itor, SA>(sa_).compute_cycle(g, ret);
    return ret;
  }

  /** Computes and returns a cycle that a specific node reaches.

      The cycle may not pass through the node, even if this one is on a
      cycle.

      @param[in] g The graph to search for cycles.
      @param[in] src The source node to start the search from (must not be null).
      @return A Path containing a cycle whose nodes src reaches, if
              there is one; an empty path otherwise.
      @throw domain_error if src is null.
      @throw bad_alloc if there is not enough memory.
   */
  [[nodiscard]] Path<GT> operator () (const GT &g, typename GT::Node *src) const
  {
    Path<GT> ret(g);
    (void) Tarjan_Connected_Components<GT, Itor, SA>(sa_).compute_cycle(g, src, ret);
    return ret;
  }
};
}  // end namespace Aleph

#endif  // TARJAN_H
