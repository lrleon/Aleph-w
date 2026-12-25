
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


#ifndef LOAD_DIGRAPH_H
#define LOAD_DIGRAPH_H

/** @file load_digraph.H
    @brief Utilities for loading directed graphs from pipe-separated files.

    Provides functions to load a directed graph from two input streams:
    one for nodes (pipe-separated fields) and one for arcs (space/comma
    separated pairs of node IDs). Also provides DOT format export with
    optional styling based on node attributes.

    @par Example: Loading graph from files
    @code
    #include <load_digraph.H>
    #include <fstream>
    
    // Create node file (pipe-separated: id|name|value)
    // nodes.txt:
    // 1|Node_A|100
    // 2|Node_B|200
    // 3|Node_C|300
    
    // Create arc file (space-separated: src dst)
    // arcs.txt:
    // 1 2
    // 2 3
    // 1 3
    
    ifstream nodes_file("nodes.txt");
    ifstream arcs_file("arcs.txt");
    
    Digrafo g;
    load_digraph(g, nodes_file, arcs_file);
    
    // Graph now loaded with 3 nodes and 3 arcs
    cout << "Nodes: " << g.get_num_nodes() << endl;
    cout << "Arcs: " << g.get_num_arcs() << endl;
    @endcode

    @par Example: Exporting to DOT format
    @code
    ofstream dot_file("graph.dot");
    save_in_dot(g, dot_file);
    // Creates DOT file for visualization with Graphviz
    @endcode

    @ingroup Graphs
 *  @author Leandro Rabindranath León
*/

#include <fstream>
#include <string>
#include <string_view>
#include <tpl_graph.H>
#include <generate_graph.H>
#include <topological_sort.H>
#include <Tarjan.H>

namespace Aleph
{

/// Node payload: (id, fields) where fields come from the input row.
using Info_Nodo = std::pair<std::string, DynDlist<std::string>>;

/// Node type for the digraph.
using Nodo = Graph_Node<Info_Nodo>;

/// Arc type for the digraph (edge info is a string).
using Arco = Graph_Arc<std::string>;

/// Digraph type used by the loader.
using Digrafo = List_Digraph<Nodo, Arco>;

/** @brief Split a text into tokens using a separator set.

    Tokenizes the input text by splitting on any character in the
    separators set. Empty tokens are not included.

    @param text The text to split.
    @param separators String containing separator characters.
    @param words Output list to receive the tokens.

    @ingroup Graphs
*/
inline void split(const std::string & text,
                  const std::string & separators,
                  DynDlist<std::string> & words)
{
  const size_t n = text.length();
  size_t start = text.find_first_not_of(separators);

  while (start < n)
    {
      size_t stop = text.find_first_of(separators, start);
      if (stop > n)
        stop = n;
      words.append(text.substr(start, stop - start));
      start = text.find_first_not_of(separators, stop + 1);
    }
}

/** @brief Functor to compare nodes by their ID.
    @ingroup Graphs
*/
struct Equal_Node
{
  /** @brief Compare two node info objects by ID.
      @param o1 First node info.
      @param o2 Second node info.
      @return true if IDs are equal.
  */
  bool operator()(const Info_Nodo & o1, const Info_Nodo & o2) const
  {
    return o1.first == o2.first;
  }
};

/** @brief Find or create a node by ID.

    Searches for a node with the given ID in the graph. If not found,
    creates a new node with empty fields.

    @param g The digraph to search.
    @param s The node ID to find.
    @return Pointer to the found or created node.

    @note This performs a linear search. For large graphs, consider
          using a hash index.

    @ingroup Graphs
*/
inline Digrafo::Node * search_node(Digrafo & g, const std::string & s)
{
  // Linear search by id
  for (auto it = g.get_node_it(); it.has_curr(); it.next_ne())
    {
      auto *n = it.get_curr();
      if (n->get_info().first == s)
        return n;
    }
  // Not found -> insert a node with empty fields list
  DynDlist<std::string> empty_fields;
  return g.insert_node(Info_Nodo(s, empty_fields));
}

/// Minimum expected columns for a node record.
constexpr size_t MIN_NODE_FIELDS = 7;

/** @brief Load nodes and arcs from streams into the directed graph.

    Reads nodes from a pipe-separated file and arcs from a space/comma
    separated file, populating the graph.

    The nodes file format:
    - First line is a header (ignored)
    - Subsequent lines: field1|field2|...|fieldN
    - Lines with fewer than MIN_NODE_FIELDS are skipped
    - field[0] is used as the node ID

    The arcs file format:
    - Each line: source_id target_id (or source_id,target_id)
    - Lines with fewer than 2 IDs are skipped
    - If a referenced node doesn't exist, it's created with empty fields

    @param g The digraph to populate.
    @param nodes_input Input stream for node data.
    @param arcs_input Input stream for arc data.

    @ingroup Graphs
*/
inline void load_digraph(Digrafo & g,
                         std::istream & nodes_input,
                         std::istream & arcs_input)
{
  std::string line;

  // Skip header line if present
  std::getline(nodes_input, line);

  while (std::getline(nodes_input, line))
    {
      DynDlist<std::string> fields;
      split(line, "|", fields);
      if (fields.size() < MIN_NODE_FIELDS)
        continue;
      g.insert_node(Info_Nodo(fields[0], fields));
    }

  while (std::getline(arcs_input, line))
    {
      DynDlist<std::string> nums;
      split(line, " ,", nums);
      if (nums.size() < 2)
        continue;
      g.insert_arc(search_node(g, nums[0]), search_node(g, nums[1]));
    }
}

/** @brief Configuration options for DOT file generation.

    These variables control the appearance of the generated DOT output.
    They are inline variables to avoid ODR violations while maintaining
    the original API.

    @note Consider using a configuration struct instead of global variables
          in new code.

    @ingroup Graphs
*/
/// @{

/// If true, include power value in node labels.
inline bool with_power = false;

/// If true, include NES percentage in node labels.
inline bool with_nes = false;

/// If true, show only the node number, not the full label.
inline bool only_num = false;

/// If true, set node shapes based on class field.
inline bool with_class = false;

/// Font size for the DOT output.
inline size_t font_size = 6;

/// If true, use vertical layout (default).
inline bool vertical = true;

/// @}

/** @brief A field of a node, or an empty text if the node has not so many.

    A node that only an arc names has no fields.

    @param[in] info The info of the node.
    @param[in] i The number of the field, from 0.
    @return The field.

    @ingroup Graphs
*/
inline const std::string & node_field(const Info_Nodo & info, const size_t i)
{
  static const std::string none;
  return i < info.second.size() ? info.second[i] : none;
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

    @ingroup Graphs
*/
inline std::ostream & write_dot_id(std::ostream & output, const std::string_view id)
{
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

/** @brief Generate a DOT representation of the digraph.

    Creates a DOT file suitable for rendering with Graphviz. The output
    includes:
    - Node colors based on the "plazo" field (cp=Green, mp=Yellow, lp=Red)
    - Optional labels showing power and NES values
    - Optional shapes based on the "class" field
    - Cycle detection with warning comments
    - Topological ranking for acyclic graphs

    The appearance is controlled by the global configuration variables:
    with_power, with_nes, only_num, with_class, font_size.

    A node without fields, as load_digraph() creates those that only the
    arcs name, has its id in its label, and nothing else. Before 7.11.2 it
    threw with one.

    @param g The digraph to export.
    @param output Output stream for the DOT data.

    @ingroup Graphs
*/
inline void generate_dot_file(Digrafo & g, std::ostream & output)
{
  output << "digraph G {\n"
         << "fontsize = " << font_size << "\n";

  for (Node_Iterator<Digrafo> it(g); it.has_curr(); it.next_ne())
    {
      Digrafo::Node *p = it.get_curr();
      Info_Nodo & info = p->get_info();
      write_dot_id(output, info.first) << " [";
      const std::string & plazo = node_field(info, 1);
      if (plazo == "cp")
        output << "color=Green";
      else if (plazo == "mp")
        output << "color=Yellow";
      else if (plazo == "lp")
        output << "color=Red";

      // a quote in the id or in a field goes escaped
      auto text = [&output] (const std::string & s) { graphviz_detail::write_text_in_label(output, s); };
      output << " label=\"";
      text(info.first);

      const bool has_fields = not info.second.is_empty();
      if (not only_num and has_fields)
        {
          output << "\\n";
          text(node_field(info, 6));
        }

      if (with_power and has_fields)
        {
          output << "\\nP=";
          text(node_field(info, 5));
        }

      if (with_nes and has_fields)
        {
          output << "\\n";
          text(node_field(info, 4));
          output << "%";
        }

      output << "\" ";

      if (with_class)
        {
          const std::string & clase = node_field(info, 2);
          if (clase == "it")
            output << " shape = box ";
          else if (clase == "ef")
            output << " shape = ellipse ";
          else if (clase == "pp")
            output << " shape = hexagon ";
        }

      output << "]\n";
    }

  Path<Digrafo> p(g);
  const bool with_cycle = Compute_Cycle_In_Digraph<Digrafo>()(g, p);
  if (with_cycle)
    {
      output << "// WARNING: Cycle detected in ";
      for (Path<Digrafo>::Iterator it(p); it.has_curr(); it.next_ne())
        {
          Info_Nodo & info = it.get_current_node_ne()->get_info();
          output << "(" << info.first << ")" << node_field(info, 6);
          if (not it.is_in_last())
            output << "->";
        }
      output << "\n";
    }
  else
    {
      DynList<DynList<Digrafo::Node *>> ranks;

      Q_Topological_Sort<Digrafo>()(g, ranks);

      for (auto it = ranks.get_it(); it.has_curr(); it.next_ne())
        {
          DynList<Digrafo::Node *> & level = it.get_curr();
          output << "{ rank = same; \n";
          for (auto ni = level.get_it(); ni.has_curr(); ni.next_ne())
            write_dot_id(output, ni.get_curr()->get_info().first) << " ";
          output << "}\n";
        }
    }

  for (Arc_Iterator<Digrafo> it(g); it.has_curr(); it.next_ne())
    {
      Digrafo::Arc *a = it.get_curr();
      write_dot_id(output, g.get_src_node(a)->get_info().first) << " -> ";
      write_dot_id(output, g.get_tgt_node(a)->get_info().first) << "\n";
    }

  output << "}\n";
}

} // end namespace Aleph

// Backward compatibility: expose types and functions at global scope
using Aleph::Info_Nodo;
using Aleph::Nodo;
using Aleph::Arco;
using Aleph::Digrafo;
using Aleph::split;
using Aleph::Equal_Node;
using Aleph::search_node;
using Aleph::load_digraph;
using Aleph::generate_dot_file;
using Aleph::with_power;
using Aleph::with_nes;
using Aleph::only_num;
using Aleph::with_class;
using Aleph::font_size;
using Aleph::vertical;
using Aleph::MIN_NODE_FIELDS;

#endif // LOAD_DIGRAPH_H
