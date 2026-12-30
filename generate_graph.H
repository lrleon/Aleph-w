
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


/** @file generate_graph.H
 *  @brief Graph visualization and output generation utilities.
 *
 *  This file provides functions for generating graph representations in
 *  various formats suitable for visualization tools and external processing.
 *
 *  ## Supported Formats
 *
 *  - **DOT (Graphviz)**: For generating PNG, SVG, PDF visualizations
 *  - **Custom text formats**: For debugging and logging
 *
 *  ## Key Functions
 *
 *  - `generate_dot()` - Generate DOT format output
 *  - `generate_cross_graph()` - Create cross product of graphs
 *  - `generate_path()` - Create a path graph
 *  - `generate_cycle()` - Create a cycle graph
 *  - `generate_complete()` - Create complete graph K_n
 *
 *  ## DOT Format Example
 *
 *  The DOT format is used by Graphviz tools (dot, neato, etc.):
 *
 *  ```dot
 *  digraph G {
 *    A -> B [label="5"];
 *    B -> C [label="3"];
 *    A -> C [label="10"];
 *  }
 *  ```
 *
 *  ## Usage Example
 *
 *  ```cpp
 *  List_Graph<Node, Arc> g;
 *  // ... build graph ...
 *
 *  // Generate DOT file
 *  std::ofstream out("graph.dot");
 *  generate_dot(g, out);
 *  out.close();
 *
 *  // Then run: dot -Tpng graph.dot -o graph.png
 *  ```
 *
 *  ## Special Graph Generators
 *
 *  ```cpp
 *  // Create path P_5: 0-1-2-3-4
 *  auto path = generate_path<Graph>(5);
 *
 *  // Create cycle C_6: 0-1-2-3-4-5-0
 *  auto cycle = generate_cycle<Graph>(6);
 *
 *  // Create complete graph K_4
 *  auto complete = generate_complete<Graph>(4);
 *  ```
 *
 *  @see random_graph.H For random graph generation
 *  @see tpl_graph.H Graph data structures
 *
 *  @ingroup Graphs
 *  @author Leandro Rabindranath León
 */

# ifndef GENERATE_GRAPH_H
# define GENERATE_GRAPH_H

# include <ah-graph-concepts.H>

# include <cstddef>
# include <fstream>
# include <locale>
# include <sstream>
# include <string>
# include <string_view>
# include <type_traits>
# include <ah-errors.H>
# include <generate_tree.H>
# include <tpl_dynArray.H>
# include <tpl_sort_utils.H>
# include <tpl_graph.H>
# include <topological_sort.H>

using namespace Aleph;

namespace Aleph {


  /** Whether the digraph g has, among the arcs that sa shows, an arc from
      src to tgt and another from tgt to src; false if g is not a digraph.

      @throw anything that sa throws
  */
  template <AlephGraph GT, ArcFilter<GT> SA> inline static
  bool is_there_a_double_arc(const GT *          g,
                             typename GT::Node * src,
                             typename GT::Node * tgt,
                             const SA &          sa) noexcept(nothrow_arc_filter_v<GT, SA>)
  {
    if (not g->is_digraph())
      return false;

    return search_arc<GT,SA>(*g, src, tgt, sa) != nullptr and
      search_arc<GT,SA>(*g, tgt, src, sa) != nullptr;
  }


  /** Search a node in an array, from its first entry on.

      @param[in] nodes the array of nodes
      @param[in] p the node to search
      @return the position of `p` in the array, as `sequential_search()`
      gives it
  */
  template <AlephGraph GT>
  static std::ptrdiff_t search_node(DynArray<typename GT::Node *> & nodes,
                                    typename GT::Node * p) noexcept
  {
    return sequential_search(nodes, p, 0, nodes.size() - 1);
  }


  /// What the writers of Graphviz use
  namespace graphviz_detail
  {
    /** A number in the format, whose punctuation is that of C: a stream of
        another region wrote 0.4 as `0,4`, and the node 1000 as `1.000`,
        which DOT reads as two.

        @param[in] x the number.
        @return its text.
    */
    inline std::string number_text(const double x)
    {
      std::ostringstream text;
      text.imbue(std::locale::classic());
      text << x;
      return text.str();
    }

    /** The value of a numeric attribute of DOT. The numbers of DOT have no
        exponent, `1e-05` is a node and a number, but a text between quotes
        may have one.

        @param[in] x the number.
        @return its text, between quotes if it needs them.
    */
    inline std::string number_attribute(const double x)
    {
      const std::string text = number_text(x);
      return text.find('e') == std::string::npos ? text : '"' + text + '"';
    }

    /** The arcs that a filter shows between the nodes that a table has: an
        arc filter for the algorithms on the subgraph of those nodes. It
        asks nothing to the filter of the nodes, whose answers, once for
        each node, made the table.

        It keeps the addresses of the graph and of the table, and a copy of
        the filter of the arcs.

        @tparam GT Type of the graph.
        @tparam SA Type of the filter of the arcs.
    */
    template <class GT, class SA>
    struct Arcs_Between_Written
    {
      const GT * g; ///< The graph of the arcs
      const DynMapTreap<typename GT::Node *, size_t> * nodes; ///< The nodes that are written
      SA sa; ///< The filter of the arcs

      /// Whether the table has every node, and there is nothing to search
      bool all = nodes->size() == g->get_num_nodes();

      /// Whether `sa` shows `a` and the table has its two ends
      bool operator () (typename GT::Arc * a)
      {
        return static_cast<bool>(sa(static_cast<typename GT::Arc *>(a)))
               and (all or (nodes->search(g->get_src_node(a)) != nullptr
                            and nodes->search(g->get_tgt_node(a)) != nullptr));
      }
    };

    /** Write the arcs that a filter shows between the nodes written.

        @param[in] g the graph.
        @param[in] out the stream.
        @param[in] nodes the number of each node that is written.
        @param[in] arrow what goes between the two numbers of an arc.
        @param[in] sa the filter of the arcs, which the iterator copies.
        @param[in] write_attrs writes the attributes of an arc.
    */
    template <class GT, class SA, class Write_Attrs>
    void write_arcs(const GT & g, std::ostream & out,
                    const DynMapTreap<typename GT::Node *, size_t> & nodes,
                    const char * arrow, SA & sa, Write_Attrs write_attrs)
    {
      for (Arc_Iterator<GT, SA> it(g, sa); it.has_curr(); it.next_ne())
        {
          auto a = it.get_current_arc_ne();
          const auto src = nodes.search(g.get_src_node(a));
          const auto tgt = nodes.search(g.get_tgt_node(a));
          if (src == nullptr or tgt == nullptr)
            continue; // it leads to a node that is not written

          out << std::to_string(src->second) << arrow << std::to_string(tgt->second) << " [";
          write_attrs(a);
          out << "]" << std::endl;
        }
    }

    /** Write a text between the quotes of a label.

        A quote would end the label, so that one goes after a backslash, but
        one that is after an escaping backslash already: a text can have the
        escapes of DOT, as `\n`, and they stay as they are. A backslash at
        the end, which would escape the quote that ends the label, goes
        twice.

        @param[in] out the stream.
        @param[in] text the text.
        @throw domain_error if the text has a NUL character, with which
        Graphviz cannot read the file.
    */
    inline void write_text_in_label(std::ostream & out, const std::string_view text)
    {
      ah_domain_error_if(text.find('\0') != std::string_view::npos)
        << "The text of a label has a NUL character, which DOT cannot have";

      bool escaped = false; // whether a backslash escapes the next character
      size_t from = 0;      // the first character that is not written yet
      for (size_t i = 0; i < text.size(); ++i)
        {
          if (text[i] == '"' and not escaped)
            {
              out << text.substr(from, i - from) << '\\';
              from = i;
            }
          escaped = text[i] == '\\' and not escaped;
        }
      out << text.substr(from);
      if (escaped)
        out << '\\';
    }

    /** Write an info between the quotes of a label, as operator << writes
        it, with its quotes escaped as those of a text. The stream gets the
        format and the state that the operator leaves, and then it throws if
        it is to throw for that state. If the operator throws by itself, the
        stream stays as it was.

        @param[in] out the stream.
        @param[in] info the info of a node or of an arc.
        @throw std::ios_base::failure if the stream throws for its state.
    */
    template <class Info>
    void write_in_label(std::ostream & out, Info && info)
    {
      using T = std::remove_cvref_t<Info>;
      if constexpr (std::is_arithmetic_v<T> and sizeof(T) > 1)
        out << info;
      else if constexpr (std::is_same_v<T, std::string> or std::is_same_v<T, std::string_view>)
        write_text_in_label(out, info);
      else
        {
          const std::ios::iostate throws = out.exceptions();
          std::ostringstream text;
          text.copyfmt(out); // a number is written as in the stream
          text.exceptions(std::ios::goodbit); // the stream is what throws
          text << info;
          write_text_in_label(out, text.str());
          out.copyfmt(text); // as the info left it
          out.exceptions(throws);
          out.setstate(text.rdstate());
        }
    }
  } // namespace graphviz_detail

/** @brief Generate a graphpic specification for graph visualization.
   *
   *  Creates a text specification for the graphpic drawing program.
   *  Handles both graphs and digraphs, with support for curved arcs
   *  when bidirectional edges exist.
   *
   *  ## Template Parameters
   *
   *  - **GT**: Graph or digraph type
   *  - **Write_Node**: Functor returning node label as string
   *  - **Write_Arc**: Functor returning arc label as string  
   *  - **Shade_Node**: Functor returning shading command (e.g., "SHADOW-NODE")
   *  - **Shade_Arc**: Functor returning shading command (e.g., "SHADOW-ARC")
   *  - **SA**: Arc filter class
   *
   *  @param g The graph or digraph to visualize
   *  @param xdist Horizontal distance between nodes
   *  @param ydist Vertical distance between levels (currently unused)
   *  @param output Output stream for the graphpic specification
   *  @param sa the filter of the arcs, which each iterator copies
   *
   *  @see Filter_Iterator For arc filtering
   *  @ingroup Graphs
   */
  template <AlephGraph GT,
            class Write_Node, class Write_Arc,
            class Shade_Node, class Shade_Arc, ArcFilter<GT> SA>
  void generate_graphpic(const GT &      g,
                         const double &  xdist,
                         [[maybe_unused]] const double &  ydist,
                         std::ostream & output,
                         SA sa = SA())
  {
    DynArray<typename GT::Node *> nodes;
    typename GT::Node_Iterator it(g);
    for (int i = 0; it.has_curr(); it.next_ne(), ++i)
      {
        auto p = it.get_current_node_ne();

        nodes[i] = p;

        if (Shade_Node() (p).size() != 0)
          output << Shade_Node() (p) << " " << std::to_string(i) << std::endl;

        const std::string text_node = Write_Node () (p);

        if (text_node.size() == 0)
          continue;

        output << "NODE-TEXT " << std::to_string(i) << " ";
        write_between_quotes(output, text_node);
        output << " 0 0" << std::endl;
      }

    for (Arc_Iterator<GT, SA> it(g, sa); it.has_curr(); it.next_ne())
      {
        auto a = it.get_current_arc_ne();
        auto src = g.get_src_node(a);
        auto tgt = g.get_tgt_node(a);

        const std::string src_idx = std::to_string(search_node <GT> (nodes, src));
        const std::string tgt_idx = std::to_string(search_node <GT> (nodes, tgt));

        if (is_there_a_double_arc <GT, SA> (&g, src, tgt, sa))
          output << "CURVE-ARC " << src_idx << " " << tgt_idx << " "
                 << graphviz_detail::number_text(xdist/5) << " L" << std::endl;
        else
          output << "ARC " << src_idx << " " << tgt_idx << std::endl;

        if ( Shade_Arc()(a).size() != 0)
          output << Shade_Arc()(a) << " "
                 << src_idx << " " << tgt_idx << " " << std::endl;

        const std::string text_arc = Write_Arc() (a);

        if (text_arc.size() == 0)
          continue;

        output << "ARC-TEXT " <<  src_idx << " " << tgt_idx << " ";
        write_between_quotes(output, text_arc);
        output << " 0 0 " << std::endl;
      }
  }

  /** @brief Write the id of a node in DOT.

      It goes as it is if it has only letters, digits and `_`, is a number or
      has no digit first, and is no keyword of DOT; else, between quotes.
      Without them, `part-2` was two nodes, `part` and `-2`, and `Node` gave
      attributes to every node.

      Between the quotes, a quote goes after a backslash, and a backslash goes
      twice. DOT takes the one before a quote out, and keeps every other one,
      so that the node has two for each one of the id, and two ids are always
      two nodes: DOT has no way to write an id that ends with one backslash.

      @note Graphviz takes out an end of line that goes before a quote or a
      backslash, or at the end of the id.

      @param[in] output The stream.
      @param[in] id The id.
      @return The stream.
      @throw domain_error If the id has a NUL character, with which Graphviz
      cannot read the file.

      @ingroup Graphs
  */
  inline std::ostream & write_dot_id(std::ostream & output, const std::string_view id)
  {
    ah_domain_error_if(id.find('\0') != std::string_view::npos)
      << "The id of a node has a NUL character, which DOT cannot have";

    size_t digits = 0, others = 0; // the letters and _, and what needs the quotes
    for (const char c : id)
      if (c >= '0' and c <= '9')
        ++digits;
      else if (not (c == '_' or (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z')))
        ++others;

    bool bare = others == 0 and not id.empty()
                and (digits == id.size() or not (id[0] >= '0' and id[0] <= '9'));
    for (const std::string_view keyword : {"node", "edge", "graph", "digraph", "subgraph", "strict"})
      if (id.size() == keyword.size())
        {
          size_t i = 0;
          while (i < id.size() and (id[i] | 0x20) == keyword[i]) // in any case
            ++i;
          bare = bare and i < id.size();
        }
    if (bare)
      return output << id;

    output << '"';
    for (const char c : id)
      {
        if (c == '"' or c == '\\')
          output << '\\';
        output << c;
      }
    return output << '"';
  }

/** @brief Generate a Graphviz DOT specification for graph visualization.
   *
   *  Creates a DOT format specification for the Graphviz system (dot, neato, etc.).
   *  Supports both graphs and digraphs with configurable layout direction.
   *
   *  ## Template Parameters
   *
   *  - **GT**: Graph or digraph type
   *  - **Write_Node**: Functor returning node label
   *  - **Write_Arc**: Functor returning arc label
   *  - **Shade_Node**: Returns true to apply bold style to node
   *  - **Shade_Arc**: Returns true to apply bold style to arc
   *  - **Dashed_Node**: (unused) For dashed node borders
   *  - **Dashed_Arc**: (unused) For dashed arc lines
   *  - **SA**: Arc filter class
   *  - **SN**: Node filter class, built as `SN()`: the nodes that it hides
   *    are not written, nor the arcs that lead to them
   *
   *  @param g The graph or digraph to visualize
   *  @param output Output stream for the DOT specification
   *  @param rankdir Layout direction: "TB" (top-bottom), "BT", "LR", "RL"
   *  @param ranksep Separation between ranks (topological levels)
   *  @param nodesep Separation between nodes in the same rank
   *  @param sa the filter of the arcs, which each iterator copies
   *
   *  The text that Write_Node or Write_Arc gives goes between quotes, with
   *  its own escaped if they are not already. The numbers of the format
   *  do not follow the locale of the stream.
   *
   *  @note SN is asked once for each node.
   *
   *  @note Before 7.11.2, an arc to a node that SN hides was written as
   *  an arc to a node -1, and a quote in a text ended its label.
   *
   *  @see Filter_Iterator For node/arc filtering
   *  @ingroup Graphs
   */
  template <AlephGraph GT,
            class Write_Node,
            class Write_Arc,
            class Shade_Node,
            class Shade_Arc,
            class Dashed_Node,
            class Dashed_Arc,
            ArcFilter<GT> SA,
            NodeFilter<GT> SN>
  void generate_graphviz(const GT & g, std::ostream & output,
                         const std::string & rankdir = "TB",
                         float ranksep          = 0.2,
                         float nodesep          = 0.2,
                         SA sa                  = SA())
  {
    output << "// Generated by generate_graphviz() from Aleph-w library. See at:" << std::endl
           << "// http://webdelprofesor.ula.ve/ingenieria/lrleon/aleph/html/index.html" << std::endl
           << "// for documentation" << std::endl
           << "// Copyleft Leandro Rabindranath Leon lrleon@ula.ve" << std::endl
           << "// for using of graphviz system. See at http://graphviz.org/" 
           << std::endl << std::endl;
    std::string arc_str;
    if (g.is_digraph())
      {
        arc_str = " -> ";
        output << "digraph {" << std::endl;
      }
    else
      {
        arc_str = " -- ";
        output << "graph {" << std::endl;
      }
    output << std::endl
           << "rankdir = " << rankdir << std::endl
           << "style = none" << std::endl
           << "truecolor=false" << std::endl
           << "ranksep = " << graphviz_detail::number_attribute(ranksep) << std::endl
           << "nodesep = " << graphviz_detail::number_attribute(nodesep) << std::endl << std::endl;

    DynMapTreap<typename GT::Node *, size_t> nodes; // the number of each one

    Node_Iterator<GT, SN> it(g);
    for (size_t i = 0; it.has_curr(); it.next_ne(), ++i)
      {
        output << std::to_string(i) << " [ ";

        auto p = it.get_current_node_ne();
        nodes.insert(p, i);

        if (Shade_Node () (p))
          output << "style = bold ";

        const std::string text_node = Write_Node () (p);

        if (text_node.size() != 0)
          {
            output << "label = \"";
            graphviz_detail::write_text_in_label(output, text_node);
            output << '"';
          }
        output << "]" << std::endl;
      }

    output << std::endl;

    auto write_attrs = [&output] (typename GT::Arc * a)
      {
        if (Shade_Arc () (a))
          output << "style = bold ";

        const std::string text_arc = Write_Arc() (a);
        if (text_arc.size() == 0)
          return;

        output << "label = \"";
        graphviz_detail::write_text_in_label(output, text_arc);
        output << '"';
      };
    graphviz_detail::write_arcs<GT, SA>(g, output, nodes, arc_str.c_str(), sa, write_attrs);

    output << "}" << std::endl;
  }


/** @brief Generate Graphviz DOT output with custom attribute functors.
   *
   *  Creates a DOT specification using custom functors to generate
   *  node and arc attributes. This is the most flexible version,
   *  allowing complete control over the DOT output.
   *
   *  ## Attribute Functors
   *
   *  - **Node_Attr**: Called as `node_attr(g, node, out)` to write attributes
   *  - **Arc_Attr**: Called as `arc_attr(g, arc, out)` to write attributes
   *
   *  Example attribute functor:
   *  ```cpp
   *  struct MyNodeAttr {
   *    void operator()(const Graph& g, Graph::Node* n, std::ostream& out) {
   *      out << "label=\"" << n->get_info() << "\" color=blue";
   *    }
   *  };
   *  ```
   *
   *  @tparam GT Graph type
   *  @tparam Node_Attr Node attribute generator functor
   *  @tparam Arc_Attr Arc attribute generator functor
   *  @tparam SN Node filter class, built as `SN()`: the nodes that it
   *          hides are not written, nor the arcs that lead to them
   *  @tparam SA Arc filter class
   *
   *  @param g Graph to visualize
   *  @param out Output stream for DOT specification
   *  @param node_attr Functor for node attributes
   *  @param arc_attr Functor for arc attributes
   *  @param rankdir Layout direction: "TB", "BT", "LR", "RL"
   *  @param sa the filter of the arcs, which each iterator copies
   *
   *  @see Filter_Iterator For filtering
   *  @ingroup Graphs
   */
  template <AlephGraph GT,
            class Node_Attr,
            class Arc_Attr,
            NodeFilter<GT> SN,
            ArcFilter<GT> SA>
  void generate_graphviz(const GT & g, std::ostream & out,
                         Node_Attr  node_attr = Node_Attr(),
                         Arc_Attr   arc_attr  = Arc_Attr(),
                         const std::string & rankdir     = "TB",
                         SA sa = SA())
  {
    out << "// Generated by generate_graphviz() from Aleph-w library" << std::endl
        << "// See at:"
        << "// http://webdelprofesor.ula.ve/ingenieria/lrleon/aleph/html/index.html" << std::endl
        << "// for documentation of Aleph-w library" << std::endl
        << "// Copyleft Leandro Rabindranath Leon lrleon@ula.ve" << std::endl
        << "// for using of graphviz system. See at http://graphviz.org/"
        << std::endl << std::endl
        << (g.is_digraph() ? "digraph {" : "graph {") << std::endl
        << std::endl
        << "rankdir = " << rankdir << std::endl
        << std::endl
        << "// Node list" << std::endl
        << std::endl;

    DynMapTreap<typename GT::Node *, size_t> nodes_table;

    Node_Iterator<GT, SN> it(g);
    for (size_t i = 0; it.has_curr(); it.next_ne(), ++i)
      {
        auto p = it.get_current_node_ne();

        nodes_table.insert(p, i);

        out << std::to_string(i) << " [ ";

        node_attr (g, p, out);

        out << "]" << std::endl;
      }

    out << std::endl
        << std::endl
        << "// Arc list" << std::endl
        << std::endl;

    const char * arrow = g.is_digraph() ? "->" : "--";
    graphviz_detail::write_arcs<GT, SA>(g, out, nodes_table, arrow, sa,
                                        [&] (typename GT::Arc * a) { arc_attr(g, a, out); });

    out << "}" << std::endl;
  }

/** @brief Generate Graphviz DOT output specifically for digraphs.
   *
   *  Similar to generate_graphviz() but always outputs "digraph {}"
   *  regardless of the graph type. Useful when you want to force
   *  directed edge notation.
   *
   *  @tparam GT Graph type
   *  @tparam Node_Attr Node attribute generator
   *  @tparam Arc_Attr Arc attribute generator
   *  @tparam SN Node filter, built as `SN()`: the nodes that it hides
   *          are not written, nor the arcs that lead to them
   *  @tparam SA Arc filter
   *
   *  @param g Graph to visualize
   *  @param out Output stream
   *  @param node_attr Node attribute functor
   *  @param arc_attr Arc attribute functor
   *  @param rankdir Layout direction (default: "LR" for left-to-right)
   *  @param sa the filter of the arcs, which each iterator copies
   *
   *  @see generate_graphviz() For automatic graph/digraph detection
   *  @ingroup Graphs
   */
  template <AlephGraph GT,
            class Node_Attr,
            class Arc_Attr,
            NodeFilter<GT> SN,
            ArcFilter<GT> SA>
  void digraph_graphviz(const GT & g, std::ostream & out,
                        Node_Attr  node_attr = Node_Attr(),
                        Arc_Attr   arc_attr  = Arc_Attr(),
                        const std::string & rankdir     = "LR",
                        SA sa = SA())
  {
    out << "// Generated by generate_graphviz() from Aleph-w library" << std::endl
        << "// See at:"
        << "// http://webdelprofesor.ula.ve/ingenieria/lrleon/aleph/html/index.html" << std::endl
        << "// for documentation of Aleph-w library" << std::endl
        << "// Copyleft Leandro Rabindranath Leon lrleon@ula.ve" << std::endl
        << "// for using of graphviz system. See at http://graphviz.org/"
        << std::endl << std::endl
        << "digraph {" << std::endl
        << std::endl
        << "rankdir = " << rankdir << std::endl
        << std::endl
        << "// Node list" << std::endl
        << std::endl;

    DynMapTreap<typename GT::Node *, size_t> nodes_table;

    Node_Iterator<GT, SN> it(g);
    for (size_t i = 0; it.has_curr(); it.next_ne(), ++i)
      {
        auto p = it.get_current_node_ne();
        nodes_table.insert(p, i);

        out << std::to_string(i) << " [ ";

        node_attr (g, p, out);

        out << "]" << std::endl;
      }

    out << std::endl
        << std::endl
        << "// Arc list" << std::endl
        << std::endl;

    graphviz_detail::write_arcs<GT, SA>(g, out, nodes_table, "->", sa,
                                        [&] (typename GT::Arc * a) { arc_attr(g, a, out); });

    out << "}" << std::endl;
  }

/** @brief Generate Graphviz DOT output with topological ranking.
   *
   *  Creates a DOT specification that groups nodes by their topological
   *  rank (level in DAG). Each rank is placed in a separate subgraph
   *  for visual grouping.
   *
   *  This is useful for visualizing DAGs where the vertical position
   *  should reflect dependencies.
   *
   *  @tparam GT Graph type (must be a DAG)
   *  @tparam Node_Attr Node attribute generator
   *  @tparam Arc_Attr Arc attribute generator
   *  @tparam SN Node filter, built as `SN()`: the ranks are those of the
   *          subgraph of the nodes that it shows; the nodes that it
   *          hides are not written, nor the arcs that lead to them
   *  @tparam SA Arc filter
   *
   *  @param g Graph to visualize (should be a DAG)
   *  @param out Output stream
   *  @param node_attr Node attribute functor
   *  @param arc_attr Arc attribute functor
   *  @param rankdir Layout direction (default: "LR")
   *  @param sa the filter of the arcs, which each iterator copies, and the ranks are those
   *         of the arcs that it shows
   *  @return Number of topological ranks
   *
   *  @throw std::domain_error if there is a cycle among the nodes and the
   *         arcs that are shown.
   *
   *  @note Before 7.11.2, SN was neither applied nor built: a filter
   *  without a default constructor compiled, and hid no node.
   *
   *  @note The ranks use the counters of the nodes, which the filters
   *  must not read.
   *
   *  @see Q_Topological_Sort For rank computation
   *  @ingroup Graphs
   */
  template <AlephGraph GT,
            class Node_Attr,
            class Arc_Attr,
            NodeFilter<GT> SN,
            ArcFilter<GT> SA>
  size_t rank_graphviz(const GT & g, std::ostream & out,
                       Node_Attr  node_attr = Node_Attr(),
                       Arc_Attr   arc_attr  = Arc_Attr(),
                       const std::string & rankdir     = "LR",
                       SA sa = SA())
  {
    out << "// Generated by generate_graphviz() from Aleph-w library" << std::endl
        << "// See at:"
        << "// http://webdelprofesor.ula.ve/ingenieria/lrleon/aleph/html/index.html" << std::endl
        << "// for documentation of Aleph-w library" << std::endl
        << "// Copyleft Leandro Rabindranath Leon lrleon@ula.ve" << std::endl
        << "// for using of graphviz system. See at http://graphviz.org/"
        << std::endl << std::endl
        << "digraph {" << std::endl
        << std::endl
        << "rankdir = " << rankdir << std::endl
        << "rank = same" << std::endl
        << std::endl
        << "// Node list" << std::endl
        << std::endl;

    // The nodes that SN shows, asked once for each one, and the ranks of
    // the subgraph of them: a hidden node, without arcs, is in the first
    // rank, and is not written; that rank has no other node only if SN
    // shows none, and then there is no rank
    DynMapTreap<typename GT::Node *, size_t> nodes_table;
    for (Node_Iterator<GT, SN> it(g); it.has_curr(); it.next_ne())
      nodes_table.insert(it.get_current_node_ne(), 0);

    using Arcs = graphviz_detail::Arcs_Between_Written<GT, SA>;
    DynList<DynList<typename GT::Node*>> ranks =
      Q_Topological_Sort<GT, Out_Iterator, Arcs>(Arcs{&g, &nodes_table, sa}).ranks(g);
    size_t rank = 0, i = 0;
    for (auto rank_it = ranks.get_it(); rank_it.has_curr(); rank_it.next_ne())
      {
        DynList<typename GT::Node*> shown =
          rank_it.get_curr().filter([&nodes_table] (typename GT::Node * p) { return nodes_table.contains(p); });
        if (shown.is_empty())
          continue;

        const std::string rank_text = std::to_string(rank++);
        out << "subgraph rank_" << rank_text << std::endl
            << "{" << std::endl
            <<  "label = \"rank " << rank_text << "\"" << std::endl;
        for (auto it = shown.get_it(); it.has_curr(); it.next_ne(), ++i)
          {
            auto p = it.get_curr();
            nodes_table.find(p) = i;
            out << std::to_string(i) << " [ ";
            node_attr(g, p, out);
            out << "]" << std::endl;
          }
        out << "}" << std::endl;
      }

    out << std::endl
        << std::endl
        << "// Arc list" << std::endl
        << std::endl;

    ah_domain_error_if(i != nodes_table.size())
      << "rank_graphviz(): the digraph has a cycle, whose nodes have no rank";

    graphviz_detail::write_arcs<GT, SA>(g, out, nodes_table, "->", sa,
                                        [&] (typename GT::Arc * a) { arc_attr(g, a, out); });
    out << "}" << std::endl;

    return rank;
  }

  /// Writes the info of a node as its label, with its quotes escaped if
  /// they are not already
  template <class GT>
  struct Dft_Node_Attr
  {
    void operator () (const GT&, typename GT::Node * p, std::ostream & out)
    {
      out << "label = \"";
      graphviz_detail::write_in_label(out, p->get_info());
      out << '"';
    }
  };

  /// Writes the info of an arc as its label, as Dft_Node_Attr does
  template <class GT>
  struct Dft_Arc_Attr
  {
    void operator () (const GT&, typename GT::Arc * a, std::ostream & out)
    {
      out << "label = \"";
      graphviz_detail::write_in_label(out, a->get_info());
      out << '"';
    }
  };

/** @brief Functor class for generating Graphviz DOT specifications.
   *
   *  A high-level class that traverses a graph and generates a DOT
   *  specification for the Graphviz visualization system. The class
   *  handles the topological structure while delegating content
   *  generation to customizable attribute classes.
   *
   *  ## Template Parameters
   *
   *  - **GT**: Graph type (derived from List_Graph)
   *  - **Node_Attr**: Functor for node attributes. Invoked as:
   *    ```cpp
   *    Node_Attr()(g, node, out);  // writes to out stream
   *    ```
   *  - **Arc_Attr**: Functor for arc attributes. Invoked as:
   *    ```cpp
   *    Arc_Attr()(g, arc, out);    // writes to out stream
   *    ```
   *  - **SN**: Node filter - only the nodes that it shows are included,
   *    and the arcs between them; each function builds it as `SN()`
   *  - **SA**: Arc filter - only filtered arcs are included
   *
   *  ## Generated Output
   *
   *  For each node:
   *  ```dot
   *  i [ <Node_Attr output> ]
   *  ```
   *
   *  For each arc:
   *  ```dot
   *  src -> tgt [ <Arc_Attr output> ]   // for digraphs
   *  src -- tgt [ <Arc_Attr output> ]   // for graphs
   *  ```
   *
   *  ## Usage Example
   *
   *  ```cpp
   *  To_Graphviz<MyGraph> to_dot;
   *  std::ofstream out("graph.dot");
   *  to_dot(my_graph, out);
   *  ```
   *
   *  @note Before 7.11.2, an arc to a node that SN hides made these
   *  functions throw `std::domain_error`, or write the hidden node.
   *
   *  @see Filter_Iterator For node/arc filtering
   *  @see Dft_Node_Attr Default node attribute generator
   *  @see Dft_Arc_Attr Default arc attribute generator
   *
   *  @ingroup Graphs
   */
  template <AlephGraph GT,
            class Node_Attr = Dft_Node_Attr<GT>,
            class Arc_Attr  = Dft_Arc_Attr<GT>,
            NodeFilter<GT> SN        = Dft_Show_Node<GT>,
            ArcFilter<GT> SA        = Dft_Show_Arc<GT>>
  struct To_Graphviz
  {
    SA sa; ///< the filter of the arcs, which each generation copies

    /// Keeps sa, the filter of the arcs
    explicit To_Graphviz(SA __sa = SA()) : sa(std::move(__sa)) {}

/** @brief Generate DOT specification for a graph.
     *
     *  @param g The graph to visualize
     *  @param out Output stream for DOT specification
     *  @param node_attr Node attribute generator functor
     *  @param arc_attr Arc attribute generator functor
     *  @param rankdir Layout direction ("TB", "BT", "LR", "RL")
     */
    void operator () (const GT & g, std::ostream & out,
                      const Node_Attr & node_attr = Node_Attr(),
                      const Arc_Attr & arc_attr   = Arc_Attr(),
                      const std::string & rankdir      = "LR")
    {
      generate_graphviz <GT, Node_Attr, Arc_Attr, SN, SA>
        (g, out, node_attr, arc_attr, rankdir, sa);
    }

    void digraph(const GT & g, std::ostream & out,
                 const Node_Attr & node_attr = Node_Attr(),
                 const Arc_Attr & arc_attr   = Arc_Attr(),
                 const std::string & rankdir      = "LR")
    {
      digraph_graphviz <GT, Node_Attr, Arc_Attr, SN, SA>
        (g, out, node_attr, arc_attr, rankdir, sa);
    }

    void ranks(const GT & g, std::ostream & out,
               const Node_Attr & node_attr = Node_Attr(),
               const Arc_Attr & arc_attr   = Arc_Attr(),
               const std::string & rankdir      = "LR")
    {
      rank_graphviz <GT, Node_Attr, Arc_Attr, SN, SA>
        (g, out, node_attr, arc_attr, rankdir, sa);
    }
  };



  template <AlephGraph GT>
  struct Dummy_Attr
  {
    bool operator () (typename GT::Node *) const { return false; }

    bool operator () (typename GT::Arc *) const { return false; }
  };


/** @brief Functor for generating Graphviz specifications.
   *
   *  A convenience functor class that wraps generate_graphviz() with
   *  full template parameter control.
   *
   *  @tparam GT Graph type
   *  @tparam Write_Node Functor returning node label string
   *  @tparam Write_Arc Functor returning arc label string
   *  @tparam Shade_Node Functor for node shading (returns string command)
   *  @tparam Shade_Arc Functor for arc shading (returns string command)
   *  @tparam Dashed_Node (unused) For dashed node styling
   *  @tparam Dashed_Arc (unused) For dashed arc styling
   *  @tparam SA Arc filter
   *  @tparam SN Node filter, built as `SN()`: the nodes that it hides
   *          are not written, nor the arcs that lead to them
   *
   *  @see generate_graphviz() The underlying function
   *  @ingroup Graphs
   */
  template <AlephGraph GT, 
            class Write_Node, 
            class Write_Arc,
            class Shade_Node = Dummy_Attr<GT>, 
            class Shade_Arc = Dummy_Attr<GT>,  
            class Dashed_Node = Dummy_Attr<GT>, 
            class Dashed_Arc = Dummy_Attr<GT>, 
            ArcFilter<GT> SA = Dft_Show_Arc<GT>,
            NodeFilter<GT> SN = Dft_Show_Node<GT> > 
  struct Generate_Graphviz
  {
    SA sa; ///< the filter of the arcs, which each generation copies

    /// Keeps sa, the filter of the arcs
    explicit Generate_Graphviz(SA __sa = SA()) : sa(std::move(__sa)) {}

    /** @brief Generate DOT specification for the graph.
     *
     *  @param g Graph to visualize
     *  @param out Output stream
     *  @param rankdir Layout direction: "TB", "BT", "LR", "RL"
     *  @param ranksep Separation between ranks
     *  @param nodesep Separation between nodes
     */
    void operator () (GT & g, std::ostream & out,
                      const std::string & rankdir = "TB",
                      float ranksep = 0.4, float nodesep = 0.4)
    {
      generate_graphviz <GT, Write_Node, Write_Arc, Shade_Node, 
                         Shade_Arc, Dashed_Node, Dashed_Arc, SA, SN> 
        (g, out, rankdir, ranksep, nodesep, sa);
    }
  };

/** @brief Generate a cross-graph layout specification for graphpic.
   *
   *  Creates a graphpic specification with nodes arranged in a cross pattern.
   *  In this layout, even levels have (nodes_by_level - 1) nodes and odd
   *  levels have nodes_by_level nodes, creating a staggered pattern.
   *
   *  @tparam GT Graph type
   *  @tparam Write_Node Functor returning node label string
   *  @tparam Write_Arc Functor returning arc label string
   *  @tparam Shade_Node Functor returning shading command (e.g., "SHADOW-NODE")
   *  @tparam Shade_Arc Functor returning shading command (e.g., "SHADOW-ARC")
   *  @tparam SA Arc filter
   *
   *  @param g Graph to visualize
   *  @param nodes_by_level Nodes per level (last level may have fewer)
   *  @param xdist Horizontal distance between nodes
   *  @param ydist Vertical distance between levels
   *  @param out Output stream for graphpic specification
   *  @param sa the filter of the arcs, which each iterator copies
   *
   *  @ingroup Graphs
   */
  template <AlephGraph GT,
            class Write_Node, class Write_Arc,
            class Shade_Node, class Shade_Arc, ArcFilter<GT> SA>
  void generate_cross_graph(GT &            g, 
                            const size_t &  nodes_by_level, 
                            const double &  xdist,
                            const double &  ydist,
                            std::ostream & out,
                            SA sa = SA())
  {
    if (g.is_digraph())
      out << "cross-net-digraph ";  
    else 
      out << "cross-net-graph "; 

    out << std::to_string(g.get_num_nodes()) << " " << std::to_string(nodes_by_level) << " "
        << graphviz_detail::number_text(xdist) << " " << graphviz_detail::number_text(ydist) << std::endl
        << std::endl;
  
    generate_graphpic<GT, Write_Node, Write_Arc, Shade_Node, Shade_Arc, SA>
      (g, xdist, ydist, out, sa);
  }

  template <AlephGraph GT,
            class Write_Node, class Write_Arc,
            class Shade_Node, class Shade_Arc>
  void generate_cross_graph(GT &            g, 
                            const size_t &  nodes_by_level, 
                            const double &  xdist,
                            const double &  ydist,
                            std::ostream & out)
  {
    typedef Dft_Show_Arc<GT> DSA;
    generate_cross_graph<GT, Write_Node, Write_Arc, Shade_Node, Shade_Arc, DSA>
      (g, nodes_by_level, xdist, ydist, out);
  }

/** @brief Generate a net-graph layout specification for graphpic.
   *
   *  Creates a graphpic specification with nodes arranged in a regular
   *  grid (net) pattern. Each level has exactly nodes_by_level nodes.
   *
   *  @tparam GT Graph type
   *  @tparam Write_Node Functor returning node label string
   *  @tparam Write_Arc Functor returning arc label string
   *  @tparam Shade_Node Functor returning shading command (e.g., "SHADOW-NODE")
   *  @tparam Shade_Arc Functor returning shading command (e.g., "SHADOW-ARC")
   *  @tparam SA Arc filter
   *
   *  @param g Graph to visualize
   *  @param nodes_by_level Nodes per level (last level may have fewer)
   *  @param xdist Horizontal distance between nodes
   *  @param ydist Vertical distance between levels
   *  @param out Output stream for graphpic specification
   *  @param sa the filter of the arcs, which each iterator copies
   *
   *  @ingroup Graphs
   */
  template <AlephGraph GT, 
            class Write_Node, class Write_Arc,
            class Shade_Node, class Shade_Arc, ArcFilter<GT> SA>
  void generate_net_graph(GT &            g, 
                          const size_t &  nodes_by_level, 
                          const double &  xdist,
                          const double &  ydist,
                          std::ostream & out,
                          SA sa = SA())
  {
    if (g.is_digraph())
      out << "net-digraph ";  
    else 
      out << "net-graph "; 

    out << std::to_string(g.get_num_nodes()) << " " << std::to_string(nodes_by_level) << " "
        << graphviz_detail::number_text(xdist) << " " << graphviz_detail::number_text(ydist) << std::endl
        << std::endl;
  
    generate_graphpic<GT, Write_Node, Write_Arc, Shade_Node, Shade_Arc, SA>
      (g, xdist, ydist, out, sa);
  }

  template <AlephGraph GT, 
            class Write_Node, class Write_Arc,
            class Shade_Node, class Shade_Arc>
  void generate_net_graph(GT &            g, 
                          const size_t &  nodes_by_level, 
                          const double &  xdist,
                          const double &  ydist,
                          std::ostream & out)
  {
    typedef Dft_Show_Arc<GT> DSA;
    generate_net_graph<GT, Write_Node, Write_Arc, Shade_Node, Shade_Arc, DSA>
      (g, nodes_by_level, xdist, ydist, out);
    
  }

  template <AlephGraph GT> struct __Shade_Node
  {
    std::string operator () (typename GT::Node *) const
    {
      return "";
    }
  };


  template <AlephGraph GT> struct __Shade_Arc
  {
    std::string operator () (typename GT::Arc *) const
    {
      return "";
    }
  };


  template <AlephGraph GT, class Write_Node, class Write_Arc, ArcFilter<GT> SA>
  void generate_cross_graph(GT &            g, 
                            const size_t &  nodes_by_level, 
                            const double &  xdist,
                            const double &  ydist,
                            std::ostream & out,
                            SA sa = SA())
  {
    generate_cross_graph
      <GT, Write_Node, Write_Arc, __Shade_Node<GT>, __Shade_Arc<GT>, SA>
      (g, nodes_by_level, xdist, ydist, out, sa);
  }

  template <AlephGraph GT, class Write_Node, class Write_Arc, ArcFilter<GT> SA>
  void generate_net_graph(GT &            g, 
                          const size_t &  nodes_by_level, 
                          const double &  xdist,
                          const double &  ydist,
                          std::ostream & out,
                          SA sa = SA())
  {
    generate_net_graph
      <GT, Write_Node, Write_Arc, __Shade_Node<GT>, __Shade_Arc<GT>, SA>
      (g, nodes_by_level, xdist, ydist, out, sa);
  }


  template <AlephGraph GT, class Write_Node, class Write_Arc>
  void generate_cross_graph(GT &            g, 
                            const size_t &  nodes_by_level, 
                            const double &  xdist,
                            const double &  ydist,
                            std::ostream & out)
  {
    typedef Dft_Show_Arc<GT> DSA;
    generate_cross_graph
      <GT, Write_Node, Write_Arc, __Shade_Node<GT>, __Shade_Arc<GT>, DSA>
      (g, nodes_by_level, xdist, ydist, out);
  }

  template <AlephGraph GT, class Write_Node, class Write_Arc>
  void generate_net_graph(GT &            g, 
                          const size_t &  nodes_by_level, 
                          const double &  xdist,
                          const double &  ydist,
                          std::ostream & out)
  {
    typedef Dft_Show_Arc<GT> DSA;
    generate_net_graph 
      <GT, Write_Node, Write_Arc, __Shade_Node<GT>, __Shade_Arc<GT>, DSA>
      (g, nodes_by_level, xdist, ydist, out);
  }


} // end namespace Aleph    


# endif // GENERATE_GRAPH_H
