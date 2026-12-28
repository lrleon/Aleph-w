\defgroup IteratorFilters Iterator Filters
\brief Filtering adaptors for Aleph iterators, including graph arc/node filters.

@{

This module documents iterator-level filtering in Aleph-w.

Aleph-w provides filtering in two complementary ways:

1. **Generic filtered iterators** using \ref filter_iterator.H (\ref Aleph::Filter_Iterator)
2. **Graph-specific filtered iterators** (nodes/arcs) in \ref tpl_graph.H, built on top of \ref Aleph::Filter_Iterator

## 1) Generic `Filter_Iterator`

\ref Aleph::Filter_Iterator wraps an Aleph iterator and hides elements that do not satisfy a predicate.

Key points:
- The predicate type is the template parameter `Show_Item`.
- The wrapper preserves the usual Aleph iterator interface (`has_curr()`, `get_curr()`, `next()` / `next_ne()`, etc.).
- You can attach context via `set_cookie()` / `get_cookie()` if needed.

```cpp
#include <filter_iterator.H>
#include <tpl_dynDlist.H>

using namespace Aleph;

struct ShowEven {
  bool operator()(int x) const { return x % 2 == 0; }
};

int main()
{
  DynDlist<int> xs;
  for (int i = 1; i <= 10; ++i)
    xs.append(i);

  Filter_Iterator<DynDlist<int>, DynDlist<int>::Iterator, ShowEven> it(xs);

  for (; it.has_curr(); it.next())
    {
      auto x = it.get_curr();
      (void) x;
    }
}
```

## 2) Graph arc/node filters (practical example)

Graph traversal in Aleph-w often exposes a filter hook via a functor parameter (commonly called `Show_Arc` or `Show_Node`).
This is used throughout \ref tpl_graph.H and shortest-path algorithms like \ref Dijkstra.H.

### Example: exclude "highways" from shortest-path

If your arc payload indicates whether an arc represents a highway, you can provide a `Show_Arc` filter so that Dijkstra ignores those arcs.

```cpp
#include <tpl_graph.H>
#include <Dijkstra.H>

using namespace Aleph;

struct RoadInfo {
  double distance;
  bool is_highway;
};

using G = List_Graph<Graph_Node<int>, Graph_Arc<RoadInfo>>;

struct RoadDistance {
  using Distance_Type = double;
  double operator()(G::Arc * a) const noexcept { return a->get_info().distance; }
};

struct NoHighways {
  bool operator()(G::Arc * a) const noexcept { return !a->get_info().is_highway; }
};

int main()
{
  G g;
  auto * s = g.insert_node(0);
  auto * t = g.insert_node(1);

  g.insert_arc(s, t, RoadInfo{10.0, true});   // highway
  g.insert_arc(s, t, RoadInfo{12.0, false});  // regular road

  Dijkstra_Min_Paths<G, RoadDistance, Node_Arc_Iterator, NoHighways> dij(RoadDistance{}, NoHighways{});

  Path<G> path(g);
  auto d = dij(g, s, t, path);
  (void) d;
}
```

Notes:
- The filter functor (`NoHighways`) is the `SA` template parameter in `Dijkstra_Min_Paths`.
- The distance functor (`RoadDistance`) defines how arc weights are read.

## 3) What a filter may read

An algorithm asks the filter while it works, as many times as it needs, and each iterator has a copy of it. So a filter

- gives **the same answer** for the same arc, or node, from the start of the call to its end. One that remembers what it has seen, as to show only one arc of each pair of nodes, gives another subgraph each time that the algorithm goes through the graph;
- is **cheap**: it can be asked several times about each arc. If it goes through the arcs of a node to answer, compute the answers before;
- should tell by **the data** of the arc or of the node, that of `get_info()`, or by a table of the user;
- has a `const` call operator, which some algorithms need.

The marks, the counters and the cookies of the nodes and of the arcs (`NODE_BITS`, `NODE_COUNTER`, `NODE_COOKIE` and those of the arcs) are the working memory of the algorithms: many clear them **before they ask the filter**. A filter that shows the arcs that another algorithm marked, as those of a spanning tree, or the nodes that have an image in another graph, then sees nothing, or everything, without an error. What they held is lost too, as the images that `copy_graph()` or `map_nodes()` left in the cookies, unless the documentation of the algorithm says that it gives it back: do such a query before mapping two graphs, and not after.

| Algorithm | What the filter must not read |
|-----------|-------------------------------|
| `Graph_Traverse_DFS`, `Graph_Traverse_BFS` and their generators, `Unconnected_Components`, `Find_Path_Breadth_First`, `Directed_Find_Path`, `Compute_Cut_Nodes`, `Compute_Bridges`, `Find_Depth_First_Spanning_Tree`, `compute_bipartite()`, `Karger_Min_Cut`, `yen_k_shortest_paths()`, `eppstein_k_shortest_paths()`, `Invert_Digraph` | Any mark, counter or cookie |
| `hopcroft_karp_matching()`, `compute_maximum_cardinality_bipartite_matching()` | Any of them but the cookies of the arcs |
| `Tarjan_Connected_Components`, `Compute_Cycle_In_Digraph` | Those of the nodes; and the cookies of the arcs, if it gives the components as graphs |
| `Bellman_Ford` | Those of the arcs; the cookies and the marks `Spanning_Tree` and `Depth_First` of the nodes |
| `Prim_Min_Spanning_Tree` | Those of the arcs; the cookies and the mark `Spanning_Tree` of the nodes, and any of them if it only paints the tree |
| `Find_Eulerian_Path` | Those of the arcs; the cookies of the nodes and, in a digraph, their counters |
| `Test_Eulerian` | The cookies of the nodes and, in a digraph, their counters |
| `Dijkstra_Min_Paths`, `AStar_Min_Path` | The cookies, the `Spanning_Tree` mark and the `Min` mark of the arcs |
| `Dial_Min_Paths`, `Find_Breadth_First_Spanning_Tree` | The cookies and the `Spanning_Tree` mark |
| `Zero_One_BFS` | The cookies, the `Spanning_Tree` mark and the counters of the nodes |
| `Kruskal_Min_Spanning_Tree` | The `Spanning_Tree` mark and the counters of the nodes |
| `Q_Topological_Sort`, `Lengauer_Tarjan_Dominators`, `Stoer_Wagner_Min_Cut` | The counters of the nodes |
| `Build_Subgraph` | The cookies and the `Build_Subtree` mark |
| `Compute_Min_Cut` | The cookies and the `Depth_First` mark |
| `Bidirectional_BFS`, `chromatic_number()`, `blossom_maximum_cardinality_matching()`, `blossom_maximum_weight_matching()`, `blossom_minimum_cost_matching()`, `blossom_minimum_cost_perfect_matching()` | The cookies |
| `Copy_Graph`, if it maps the two graphs | The cookies |
| `Lengauer_Tarjan_Post_Dominators` | Any of them, the addresses and the direction of the arcs: it is asked about a reversed copy of the graph |

Those that are not in the table use at most a mark of their own, as `Find_Path` in `Find_Path_Depth_First`.

To filter by what an algorithm left, take it first out of the graph:

```cpp
using G = List_Graph<Graph_Node<int>, Graph_Arc<int>>;

// The arcs that Kruskal marked in the graph g
DynSetTree<G::Arc *> chosen;
Kruskal_Min_Spanning_Tree<G>().paint_min_spanning_tree(g);
g.for_each_arc([&chosen] (G::Arc * a)
  {
    if (IS_ARC_VISITED(a, Spanning_Tree))
      chosen.insert(a);
  });

struct In_The_Tree
{
  const DynSetTree<G::Arc *> * chosen = nullptr;
  bool operator () (G::Arc * a) const { return chosen->contains(a); }
};

Find_Path_Breadth_First<G, Node_Arc_Iterator, In_The_Tree> search(In_The_Tree{&chosen});
```

@}
