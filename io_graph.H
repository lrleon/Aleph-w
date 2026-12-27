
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


/** @file io_graph.H
 *  @brief Graph serialization and deserialization utilities.
 *
 *  This file provides the IO_Graph class for reading and writing graphs
 *  to/from files in binary and text formats. The serialization format
 *  is customizable through functor template parameters.
 *
 *  ## Features
 *
 *  - **Binary mode**: Fast, compact representation for production use
 *  - **Text mode**: Human-readable format for debugging and interchange
 *  - **Customizable serializers**: Define custom functors for node/arc data
 *  - **Filtering**: Save only nodes/arcs that pass filter predicates
 *  - **Verbose mode**: Optional progress output during I/O operations
 *
 *  ## File Format
 *
 *  ### Binary Format
 *  ```
 *  [num_nodes: size_t]
 *  [node_0 data] [node_1 data] ... [node_n-1 data]
 *  [num_arcs: size_t]
 *  [src_idx: int] [tgt_idx: int] [arc_0 data]
 *  [src_idx: int] [tgt_idx: int] [arc_1 data]
 *  ...
 *  ```
 *
 *  ### Text Format
 *  ```
 *  num_nodes
 *  num_arcs
 *  node_0_data
 *  node_1_data
 *  ...
 *  src_idx tgt_idx arc_0_data
 *  src_idx tgt_idx arc_1_data
 *  ...
 *  ```
 *
 *  ## Usage Example
 *
 *  @code{.cpp}
 *  #include <io_graph.H>
 *  #include <tpl_array.H>
#include <tpl_graph.H>
 *
 *  using Graph = List_Graph<Graph_Node<int>, Graph_Arc<double>>;
 *
 *  // Save graph to binary file
 *  Graph g;
 *  // ... populate graph ...
 *  IO_Graph<Graph> io(g);
 *  std::ofstream out("graph.bin", std::ios::binary);
 *  io.save(out);
 *
 *  // Load graph from binary file
 *  Graph g2;
 *  IO_Graph<Graph> io2(g2);
 *  std::ifstream in("graph.bin", std::ios::binary);
 *  io2.load(in);
 *
 *  // Text mode
 *  std::ofstream tout("graph.txt");
 *  io.save_in_text_mode(tout);
 *
 *  std::ifstream tin("graph.txt");
 *  io2.load_in_text_mode(tin);
 *  @endcode
 *
 *  The default functors of the text mode write an info with `<<`, in a line,
 *  and read it with `>>`, which skips blanks and ends at the next one. So
 *  they take back only infos that are one word: numbers, or a string that is
 *  not empty and has no blanks. With `New York`, an empty string, or a
 *  `char` that is a blank, the load goes out of place: it gives other infos,
 *  or takes a piece of what follows the graph, and may not say so. For those,
 *  give functors that read the whole line, as in the next section.
 *
 *  ## Custom Serializers
 *
 *  The default functors of the binary mode copy the bytes of the infos, so
 *  that they take only infos that are trivially copyable: for other ones,
 *  as `std::string`, define custom load/store functors:
 *
 *  @code{.cpp}
 *  struct MyStoreNode {
 *    void operator()(std::ofstream& out, Graph&, Graph::Node* p) {
 *      // Custom binary serialization
 *      const auto& info = p->get_info();
 *      size_t len = info.name.size();
 *      out.write(reinterpret_cast<const char*>(&len), sizeof(len));
 *      out.write(info.name.data(), len);
 *    }
 *    void operator()(std::ostream& out, Graph&, Graph::Node* p) {
 *      // Custom text serialization
 *      out << p->get_info().name << std::endl;
 *    }
 *  };
 *
 *  IO_Graph<Graph, MyLoadNode, MyStoreNode, MyLoadArc, MyStoreArc> io(g);
 *  @endcode
 *
 *  ## Portability of the binary format
 *
 *  The counts are written as `size_t` and the indices as `int`, and the
 *  default functors write the bytes of the infos, all in the order of the
 *  bytes of the machine: a binary file is read back on a machine with the
 *  same sizes and the same endianness. The text mode does not depend on
 *  them.
 *
 *  @see tpl_graph.H Graph class definitions
 *  @see load_digraph.H Alternative digraph loading utilities
 *
 *  @ingroup Graphs
 *  @author Leandro Rabindranath León
 */

#ifndef IO_GRAPH_H
#define IO_GRAPH_H

#include <algorithm>
#include <fstream>
#include <iostream>
#include <limits>
#include <locale>
#include <memory>
#include <sstream>
#include <type_traits>
#include <tpl_graph.H>
#include <ah-graph-concepts.H>
#include <ah-errors.H>

namespace Aleph
{

/// What IO_Graph uses to write and to read a text
namespace io_graph_detail
{
  /** @brief Gives a stream, while it lives, the digits that a floating number
      needs to be read back as it was.

      The stream gets its format back also if it throws when it fails.

      @tparam Number A floating type.
  */
  template <typename Number>
  class With_All_Digits
  {
    std::ios_base & stream;
    const std::ios_base::fmtflags flags;
    const std::streamsize precision;

  public:

    /// Gives the digits to s
    explicit With_All_Digits(std::ios_base & s)
      : stream(s), flags(s.flags()), precision(s.precision(std::numeric_limits<Number>::max_digits10))
    {
      stream.unsetf(std::ios_base::floatfield);
    }

    With_All_Digits(const With_All_Digits &) = delete;
    With_All_Digits & operator = (const With_All_Digits &) = delete;

    /// Gives its format back to the stream
    ~With_All_Digits()
    {
      stream.precision(precision);
      stream.flags(flags);
    }
  };

  /** @brief Writes an info with operator <<, and an end of line.

      A floating one goes with the digits that it needs to be read back as
      it was, whatever the format of the stream, which stays as it was.

      @param[in,out] output The stream.
      @param[in] info The info of a node or of an arc.
  */
  template <class Info>
  void write_info(std::ostream & output, Info & info)
  {
    if constexpr (std::is_floating_point_v<Info>)
      {
        const With_All_Digits<Info> _(output);
        output << info << std::endl;
      }
    else
      output << info << std::endl;
  }

  /** @brief Makes a stream fail if a number does not end where it was read:
      `8x` is not an 8, nor `12.5` a 12. Only a blank, or the end of the
      stream, can follow it.

      @param[in,out] input The stream.
  */
  inline void check_end_of_number(std::istream & input)
  {
    if (not input.good()) // it failed already, or it is at its end
      return;

    // The read of the number has seen what follows, which is in the buffer
    const int next = input.rdbuf()->sgetc();
    const bool blank = next == ' ' or (next >= '\t' and next <= '\r');
    if (not blank and next != std::istream::traits_type::eof())
      input.setstate(std::ios_base::failbit);
  }

  /** @brief Reads an info with operator >>, a number up to its end.

      @param[in,out] input The stream, which fails if the info cannot be read.
      @param[out] info The info of a node or of an arc.
  */
  template <class Info>
  void read_info(std::istream & input, Info & info)
  {
    input >> info;
    if constexpr (std::is_arithmetic_v<Info>)
      check_end_of_number(input);
  }

  /** @brief Gives a stream the classic locale while it lives, so that a
      text is the same in any region.

      It does not tell the buffer of the stream, whose characters are the
      same in both: some buffers move their position for that, which one
      that reads a pipe cannot do.
  */
  class With_Classic_Locale
  {
    std::ios & stream;
    const std::locale old;

    /// Gives the stream a locale, and leaves the rest of its format as it is
    void set_locale(const std::locale & locale)
    {
      std::stringbuf none; // that of the stream is not touched
      std::ios format(&none);
      format.copyfmt(stream);
      format.imbue(locale);
      stream.copyfmt(format);
    }

  public:

    /** @brief Gives the classic locale to s.

        @param[in,out] s The stream.
        @throw std::ios_base::failure if s comes with an error for which it
               throws; it then keeps its locale.
    */
    explicit With_Classic_Locale(std::ios & s) : stream(s), old(s.getloc())
    {
      if (old == std::locale::classic())
        return;

      // To give a stream its own mask makes it throw if it has such an error.
      // set_locale() would do so too, but once the locale is another one
      stream.exceptions(stream.exceptions());
      set_locale(std::locale::classic());
    }

    With_Classic_Locale(const With_Classic_Locale &) = delete;
    With_Classic_Locale & operator = (const With_Classic_Locale &) = delete;

    /// Gives its locale back to the stream
    ~With_Classic_Locale()
    {
      if (old == std::locale::classic())
        return;

      try
        {
          set_locale(old);
        }
      catch (...)
        {
          // a stream that failed, and that throws for it, does so again
        }
    }
  };
} // namespace io_graph_detail

/** @brief Default node storage functor for binary and text modes.
 *
 *  Stores node information by writing the raw bytes of get_info()
 *  to binary streams, or using operator<< for text streams.
 *
 *  @tparam GT Graph type
 *  @ingroup Graphs
 */
template <class GT>
struct Dft_Store_Node
{
  /** @brief Store node to binary stream.
   *  @param output Binary output stream
   *  @param g Reference to the graph (unused in default implementation)
   *  @param p Node pointer to store
   */
  void operator()(std::ofstream & output, GT & g, typename GT::Node * p)
  {
    (void)g;
    static_assert(std::is_trivially_copyable_v<typename GT::Node_Type>,
                  "Dft_Store_Node writes the bytes of the info: for an info that is "
                  "not trivially copyable, as std::string, give IO_Graph a functor of your own");
    output.write(reinterpret_cast<const char*>(&p->get_info()), 
                 sizeof(typename GT::Node_Type));
  }

  /** @brief Store node to text stream.
   *  @param output Text output stream
   *  @param g Reference to the graph (unused in default implementation)
   *  @param p Node pointer to store
   */
  void operator()(std::ostream & output, GT & g, typename GT::Node * p)
  {
    (void)g;
    io_graph_detail::write_info(output, p->get_info());
  }
};

/** @brief Default arc storage functor for binary and text modes.
 *
 *  Stores arc information by writing the raw bytes of get_info()
 *  to binary streams, or using operator<< for text streams.
 *
 *  @tparam GT Graph type
 *  @ingroup Graphs
 */
template <class GT>
struct Dft_Store_Arc
{
  /** @brief Store arc to binary stream.
   *  @param output Binary output stream
   *  @param g Reference to the graph (unused in default implementation)
   *  @param a Arc pointer to store
   */
  void operator()(std::ofstream & output, GT & g, typename GT::Arc * a)
  {
    (void)g;
    static_assert(std::is_trivially_copyable_v<typename GT::Arc_Type>,
                  "Dft_Store_Arc writes the bytes of the info: for an info that is "
                  "not trivially copyable, as std::string, give IO_Graph a functor of your own");
    output.write(reinterpret_cast<const char*>(&a->get_info()), 
                 sizeof(typename GT::Arc_Type));
  }

  /** @brief Store arc to text stream.
   *  @param output Text output stream
   *  @param g Reference to the graph (unused in default implementation)
   *  @param a Arc pointer to store
   */
  void operator()(std::ostream & output, GT & g, typename GT::Arc * a)
  {
    (void)g;
    io_graph_detail::write_info(output, a->get_info());
  }
};

/** @brief Default node loading functor for binary and text modes.
 *
 *  Loads node information by reading raw bytes from binary streams,
 *  or using operator>> for text streams.
 *
 *  @tparam GT Graph type
 *  @ingroup Graphs
 */
template <class GT>
struct Dft_Load_Node
{
  /** @brief Load node from binary stream.
   *  @param input Binary input stream
   *  @param g Reference to the graph (unused in default implementation)
   *  @param p Node pointer to load into
   */
  void operator()(std::ifstream & input, GT & g, typename GT::Node * p)
  {
    (void)g;
    static_assert(std::is_trivially_copyable_v<typename GT::Node_Type>,
                  "Dft_Load_Node reads the bytes of the info: for an info that is "
                  "not trivially copyable, as std::string, give IO_Graph a functor of your own");
    input.read(reinterpret_cast<char*>(&p->get_info()), 
               sizeof(typename GT::Node_Type));
  }

  /** @brief Load node from text stream.
   *  @param input Text input stream
   *  @param g Reference to the graph (unused in default implementation)
   *  @param p Node pointer to load into
   */
  void operator()(std::istream & input, GT & g, typename GT::Node * p)
  {
    (void)g;
    io_graph_detail::read_info(input, p->get_info());
  }
};

/** @brief Default arc loading functor for binary and text modes.
 *
 *  Loads arc information by reading raw bytes from binary streams,
 *  or using operator>> for text streams.
 *
 *  @tparam GT Graph type
 *  @ingroup Graphs
 */
template <class GT>
struct Dft_Load_Arc
{
  /** @brief Load arc from binary stream.
   *  @param input Binary input stream
   *  @param g Reference to the graph (unused in default implementation)
   *  @param a Arc pointer to load into
   */
  void operator()(std::ifstream & input, GT & g, typename GT::Arc * a)
  {
    (void)g;
    static_assert(std::is_trivially_copyable_v<typename GT::Arc_Type>,
                  "Dft_Load_Arc reads the bytes of the info: for an info that is "
                  "not trivially copyable, as std::string, give IO_Graph a functor of your own");
    input.read(reinterpret_cast<char*>(&a->get_info()), 
               sizeof(typename GT::Arc_Type));
  }

  /** @brief Load arc from text stream.
   *  @param input Text input stream
   *  @param g Reference to the graph (unused in default implementation)
   *  @param a Arc pointer to load into
   */
  void operator()(std::istream & input, GT & g, typename GT::Arc * a)
  {
    (void)g;
    io_graph_detail::read_info(input, a->get_info());
  }
};

/** @brief Graph serialization and deserialization class.
 *
 *  IO_Graph provides methods for saving and loading graphs to/from
 *  binary and text streams. The serialization format is customizable
 *  through template parameters for node/arc load and store functors.
 *
 *  @tparam GT Graph type (List_Graph, List_Digraph, etc.)
 *  @tparam Load_Node Functor for loading node data. Must provide:
 *          - `void operator()(std::ifstream&, GT&, typename GT::Node*)`
 *          - `void operator()(std::istream&, GT&, typename GT::Node*)`
 *  @tparam Store_Node Functor for storing node data. Must provide:
 *          - `void operator()(std::ofstream&, GT&, typename GT::Node*)`
 *          - `void operator()(std::ostream&, GT&, typename GT::Node*)`
 *  @tparam Load_Arc Functor for loading arc data. Must provide:
 *          - `void operator()(std::ifstream&, GT&, typename GT::Arc*)`
 *          - `void operator()(std::istream&, GT&, typename GT::Arc*)`
 *  @tparam Store_Arc Functor for storing arc data. Must provide:
 *          - `void operator()(std::ofstream&, GT&, typename GT::Arc*)`
 *          - `void operator()(std::ostream&, GT&, typename GT::Arc*)`
 *  @tparam NF Node filter functor (only nodes passing filter are saved)
 *  @tparam AF Arc filter functor (only arcs passing filter are saved)
 *
 *  @see Dft_Store_Node Default node storage implementation
 *  @see Dft_Store_Arc Default arc storage implementation
 *  @see Dft_Load_Node Default node loading implementation
 *  @see Dft_Load_Arc Default arc loading implementation
 *  @see Filter_Iterator For filter functor requirements
 *  @ingroup Graphs
 */
template <AlephGraph GT,
          class Load_Node  = Dft_Load_Node<GT>,
          class Store_Node = Dft_Store_Node<GT>,
          class Load_Arc   = Dft_Load_Arc<GT>,
          class Store_Arc  = Dft_Store_Arc<GT>,
          NodeFilter<GT> NF = Aleph::Dft_Show_Node<GT>,
          ArcFilter<GT> AF  = Aleph::Dft_Show_Arc<GT>>
class IO_Graph
{
  GT & g;

  Load_Node load_node   = Load_Node();
  Store_Node store_node = Store_Node();
  Load_Arc load_arc     = Load_Arc();
  Store_Arc store_arc   = Store_Arc();

  NF node_filter = NF();
  AF arc_filter  = AF();

  bool verbose_mode = false;

public:

  /** @brief Enable or disable verbose mode.
   *  
   *  When enabled, progress information is printed to std::cout
   *  during save and load operations.
   *
   *  @param v True to enable verbose output, false to disable
   */
  void set_verbose(bool v) noexcept { verbose_mode = v; }

  /** @brief Check if verbose mode is enabled.
   *  @return True if verbose mode is enabled
   */
  [[nodiscard]] bool is_verbose() const noexcept { return verbose_mode; }

  /** @brief Set the node loading functor.
   *  @param ln Node loading functor to use
   */
  void set_load_node(const Load_Node & ln) { load_node = ln; }

  /** @brief Set the node storage functor.
   *  @param sn Node storage functor to use
   */
  void set_store_node(const Store_Node & sn) { store_node = sn; }

  /** @brief Set the arc loading functor.
   *  @param la Arc loading functor to use
   */
  void set_load_arc(const Load_Arc & la) { load_arc = la; }

  /** @brief Set the arc storage functor.
   *  @param sa Arc storage functor to use
   */
  void set_store_arc(const Store_Arc & sa) { store_arc = sa; }

  /** @brief Set the node filter for save operations.
   *  @param nf Node filter functor (nodes passing filter are saved)
   */
  void set_node_filter(const NF & nf) { node_filter = nf; }

  /** @brief Set the arc filter for save operations.
   *
   *  It assigns the filter: one that cannot be assigned goes to the
   *  constructor.
   *
   *  @param af Arc filter functor (arcs passing filter are saved)
   */
  void set_arc_filter(const AF & af) requires std::is_copy_assignable_v<AF>
  {
    arc_filter = af;
  }

  /** @brief Construct from graph reference.
   *
   *  The arc filter is AF(): one without a default constructor goes to
   *  the constructor that takes it.
   *
   *  @param __g Reference to the graph to save/load
   */
  explicit IO_Graph(GT & __g) noexcept requires std::is_default_constructible_v<AF>
    : g(__g) {}

  /** @brief Construct from graph pointer.
   *
   *  The arc filter is AF(), as in the constructor from a reference.
   *
   *  @param gptr Pointer to the graph to save/load
   */
  explicit IO_Graph(GT * gptr) noexcept requires std::is_default_constructible_v<AF>
    : g(*gptr) {}

  /** @brief Construct from graph reference, with the arc filter.
   *  @param __g Reference to the graph to save/load
   *  @param af the filter of the arcs that the save operations write
   */
  IO_Graph(GT & __g, AF af) : g(__g), arc_filter(std::move(af)) {}

  /** @brief Construct from graph pointer, with the arc filter.
   *  @param gptr Pointer to the graph to save/load
   *  @param af the filter of the arcs that the save operations write
   */
  IO_Graph(GT * gptr, AF af) : g(*gptr), arc_filter(std::move(af)) {}

private:

  /// Checks that all that a save wrote went out. The stream may still have
  /// a part of it, and a disk that is full is seen when that goes out: at
  /// the close of the file, which the caller may not look at. A stream that
  /// was read up to its end takes nothing, and does not say that it failed
  static void check_saved(std::ostream & output)
  {
    output.flush();
    ah_runtime_error_if(not output.good()) << "Failed to write the graph to the stream";
  }

  /// An arc that a save writes, with the numbers of its two ends
  struct Shown_Arc
  {
    typename GT::Arc * arc; ///< The arc
    int src;                ///< The number of its source in the file
    int tgt;                ///< The number of its target in the file
  };

  /// What a save writes: the nodes that the node filter shows, each one at
  /// its number, and the arcs that the arc filter shows between them. The
  /// counts go before in the file, and each filter is asked once: one that
  /// takes a sample gave other answers when it was asked again
  struct Shown
  {
    Array<typename GT::Node *> nodes; ///< The nodes, by their numbers
    Array<Shown_Arc> arcs;            ///< The arcs
  };

  /// Asks the filters what a save writes
  Shown what_is_shown()
  {
    Shown shown;
    DynMapTreap<typename GT::Node *, int> numbers;
    for (Node_Iterator<GT, NF> it(g, node_filter); it.has_curr(); it.next_ne())
      {
        numbers.insert(it.get_curr(), static_cast<int>(shown.nodes.size()));
        shown.nodes.append(it.get_curr());
      }

    for (Arc_Iterator<GT, AF> it(g, arc_filter); it.has_curr(); it.next_ne())
      {
        auto a = it.get_curr();
        const auto src = numbers.search(g.get_src_node(a));
        const auto tgt = numbers.search(g.get_tgt_node(a));
        if (src != nullptr and tgt != nullptr)
          shown.arcs.append(Shown_Arc{a, src->second, tgt->second});
      }
    return shown;
  }

public:

  /** @brief Save graph to binary stream.
   *
   *  Writes the graph in binary format:
   *  1. Number of nodes (size_t)
   *  2. Node data for each node (via Store_Node functor)
   *  3. Number of arcs (size_t)
   *  4. For each arc: source index, target index (int), arc data (via Store_Arc)
   *
   *  @param output Binary output stream (must be opened with std::ios::binary)
   *  @throw std::runtime_error If write operations fail, as when the stream
   *         is not open or the disk is full. It flushes the stream to know.
   *
   *  @note Only nodes/arcs passing the filters are saved, an arc only with
   *        both of its ends. Each filter is asked once for each of them.
   *  @note Before 7.11.2 it did not throw if the stream failed.
   */
  void save(std::ofstream & output)
  {
    const Shown shown = what_is_shown();
    const size_t num_nodes = shown.nodes.size();
    const size_t num_arcs = shown.arcs.size();

    if (verbose_mode)
      std::cout << "Storing " << num_nodes << " nodes ... ";

    output.write(reinterpret_cast<const char*>(&num_nodes), sizeof(num_nodes));

    for (size_t i = 0; i < num_nodes; ++i)
      {
        if (verbose_mode)
          std::cout << i << " ";

        store_node(output, g, shown.nodes(i));
      }

    if (verbose_mode)
      std::cout << " done " << std::endl 
                << "Storing " << num_arcs << " arcs ... " << std::endl;

    output.write(reinterpret_cast<const char*>(&num_arcs), sizeof(num_arcs));

    for (size_t i = 0; i < num_arcs; ++i)
      {
        const auto & [a, src_idx, tgt_idx] = shown.arcs(i);

        output.write(reinterpret_cast<const char*>(&src_idx), sizeof(int));
        output.write(reinterpret_cast<const char*>(&tgt_idx), sizeof(int));

        if (verbose_mode)
          std::cout << " " << src_idx << "--" << tgt_idx << " ";

        store_arc(output, g, a);

        if (verbose_mode)
          std::cout << std::endl;
      }

    check_saved(output);

    if (verbose_mode)
      std::cout << " done " << std::endl << std::endl;
  }

  /** @brief Load graph from binary stream.
   *
   *  Reads a graph in binary format and adds its nodes and arcs to the
   *  graph, which it does not clear. If the stream fails or is corrupted,
   *  as with an arc whose end is not a node of the stream, the nodes and
   *  arcs that the load added are removed: the graph is as it was.
   *
   *  @param input Binary input stream (must be opened with std::ios::binary)
   *  @throw std::runtime_error If read operations fail or stream is corrupted
   *
   *  @note The count of nodes of the stream reserves memory for 2^20 nodes
   *        at most: beyond, the nodes are kept as they are read.
   */
  void load(std::ifstream & input)
  {
    size_t num_nodes;
    input.read(reinterpret_cast<char*>(&num_nodes), sizeof(num_nodes));
    ah_runtime_error_if(input.fail())
      << "Failed to read node count from binary stream";

    if (verbose_mode)
      std::cout << "Loading " << num_nodes << " nodes ...";

    Loaded_Nodes nodes_table(num_nodes);
    try
      {
        for (size_t i = 0; i < num_nodes; ++i)
          {
            std::unique_ptr<typename GT::Node> p(new typename GT::Node);

            if (verbose_mode)
              std::cout << " " << i;

            load_node(input, g, p.get());
            ah_runtime_error_if(input.fail())
              << "Failed to load node " << i << " from binary stream";

            nodes_table.add(g, std::move(p));
          }

        size_t num_arcs;
        input.read(reinterpret_cast<char*>(&num_arcs), sizeof(num_arcs));
        ah_runtime_error_if(input.fail())
          << "Failed to read arc count from binary stream";

        if (verbose_mode)
          std::cout << " done " << std::endl
                    << "Loading " << num_arcs << " arcs ... " << std::endl;

        for (size_t i = 0; i < num_arcs; ++i)
          {
            int src_idx;
            input.read(reinterpret_cast<char*>(&src_idx), sizeof(int));
            ah_runtime_error_if(input.fail())
              << "Failed to read source index for arc " << i;

            int tgt_idx;
            input.read(reinterpret_cast<char*>(&tgt_idx), sizeof(int));
            ah_runtime_error_if(input.fail())
              << "Failed to read target index for arc " << i;

            auto src = nodes_table.node(src_idx, i, "source");
            auto tgt = nodes_table.node(tgt_idx, i, "target");
            auto a = g.insert_arc(src, tgt);

            if (verbose_mode)
              std::cout << " " << src_idx << "--" << tgt_idx << " ";

            load_arc(input, g, a);
            ah_runtime_error_if(input.fail())
              << "Failed to load arc " << i << " data";

            if (verbose_mode)
              std::cout << std::endl;
          }
      }
    catch (...)
      {
        nodes_table.remove_from(g);
        throw;
      }

    if (verbose_mode)
      std::cout << " done " << std::endl << std::endl;
  }

  /** @brief Save graph to text stream.
   *
   *  Writes the graph in human-readable text format:
   *  ```
   *  num_nodes
   *  num_arcs
   *  node_0_data
   *  node_1_data
   *  ...
   *  src_idx tgt_idx arc_0_data
   *  src_idx tgt_idx arc_1_data
   *  ...
   *  ```
   *
   *  @param output Text output stream
   *  The text is the same whatever the locale of the stream, which gets it
   *  back at the end, and an info of a floating type goes with the digits
   *  that it needs to be read back as it was. An infinite one, or NaN, is
   *  written, but no load reads it.
   *
   *  @throw std::runtime_error If write operations fail, as save()
   *
   *  @note Only nodes/arcs passing the filters are saved, an arc only with
   *        both of its ends. Each filter is asked once for each of them.
   *  @note Before 7.11.2 it did not throw if the stream failed, it wrote a
   *        floating info with the precision of the stream, six digits if
   *        nobody changes it, and its numbers followed the locale.
   */
  void save_in_text_mode(std::ostream & output)
  {
    const io_graph_detail::With_Classic_Locale classic(output);

    const Shown shown = what_is_shown();
    const size_t num_nodes = shown.nodes.size();
    const size_t num_arcs = shown.arcs.size();

    output << num_nodes << std::endl
           << num_arcs << std::endl;

    if (verbose_mode)
      std::cout << "Storing " << num_nodes << " nodes ... ";

    for (size_t i = 0; i < num_nodes; ++i)
      {
        if (verbose_mode)
          std::cout << i << " ";

        store_node(output, g, shown.nodes(i));
      }

    if (verbose_mode)
      std::cout << " done " << std::endl 
                << "Storing " << num_arcs << " arcs ... " << std::endl;

    for (size_t i = 0; i < num_arcs; ++i)
      {
        const auto & [a, src_idx, tgt_idx] = shown.arcs(i);

        output << src_idx << " " << tgt_idx << " ";

        if (verbose_mode)
          std::cout << " " << src_idx << "--" << tgt_idx << " ";

        store_arc(output, g, a);

        if (verbose_mode)
          std::cout << std::endl;
      }

    check_saved(output);

    if (verbose_mode)
      std::cout << " done " << std::endl << std::endl;
  }

  /** @brief Load graph from text stream.
   *
   *  Reads a graph in text format and adds its nodes and arcs to the graph,
   *  which it does not clear. If the stream fails or is corrupted, as with
   *  an arc whose end is not a node of the stream, the nodes and arcs that
   *  the load added are removed: the graph is as it was.
   *
   *  The last line can be without its end of line, unless it ends in an
   *  empty info, as a label that std::getline() reads, of which there is
   *  nothing else. Before 7.11.2 such a text was rejected.
   *
   *  The numbers are those of the classic locale, whatever that of the
   *  stream, and each one ends in a blank or at the end of the text: `8x`
   *  or `12.5` are no integers.
   *
   *  A loader of the user finds the stream where the last read left it. That
   *  of the first node starts at the beginning of its line, and so do those
   *  of the others if the loader takes the end of its line, as
   *  std::getline() does: `>>` leaves it there, and the next call starts at
   *  it. That of an arc starts right after the second index, at the blank
   *  that separates it from the info: one that reads with std::getline()
   *  gets that blank, unless it drops it first with `input.ignore()`. Not
   *  with `input >> std::ws`, which takes also the blanks that start the
   *  info and, if this is empty, the end of its line. Such loaders do not
   *  suit a text whose lines end as in Windows: the carriage return is part
   *  of what they read.
   *
   *  @param input Text input stream
   *  @throw std::runtime_error If read operations fail or stream is corrupted
   *
   *  @note The count of nodes of the stream reserves memory for 2^20 nodes
   *        at most: beyond, the nodes are kept as they are read.
   *  @note Before 7.11.2 the numbers followed the locale of the stream: a
   *        text that was saved with a regional one, as 1.234,5, must be
   *        loaded with 7.11.1 and saved again. Do not wait for an error: the
   *        `1.234` that stands there for a thousand and some is read as a
   *        number between 1 and 2. What followed a number was left for the
   *        next read, or ignored.
   */
  void load_in_text_mode(std::istream & input)
  {
    const io_graph_detail::With_Classic_Locale classic(input);

    size_t num_nodes;
    size_t num_arcs;

    io_graph_detail::read_info(input, num_nodes);
    io_graph_detail::read_info(input, num_arcs);
    ah_runtime_error_if(input.fail())
      << "Failed to read node/arc count from text stream";

    if (input.good()) // without nodes, the text can end here
      {
        // The blank after the counts, or the two of an end of line of
        // Windows, are not of the first node, which may be read by lines
        const bool windows = input.peek() == '\r';
        input.ignore();
        if (windows and input.peek() == '\n')
          input.ignore();
      }

    if (verbose_mode)
      std::cout << "Loading " << num_nodes << " nodes ...";

    Loaded_Nodes nodes_table(num_nodes);
    try
      {
        for (size_t i = 0; i < num_nodes; ++i)
          {
            std::unique_ptr<typename GT::Node> p(new typename GT::Node);

            if (verbose_mode)
              std::cout << " " << i;

            load_node(input, g, p.get());
            ah_runtime_error_if(input.fail())
              << "Failed to load node " << i << " from text stream";

            nodes_table.add(g, std::move(p));
          }

        if (verbose_mode)
          std::cout << " done " << std::endl
                    << "Loading " << num_arcs << " arcs ... " << std::endl;

        for (size_t i = 0; i < num_arcs; ++i)
          {
            int src_idx;
            int tgt_idx;

            io_graph_detail::read_info(input, src_idx);
            io_graph_detail::read_info(input, tgt_idx);
            ah_runtime_error_if(input.fail())
              << "Failed to read arc " << i << " indices from text stream";

            auto src = nodes_table.node(src_idx, i, "source");
            auto tgt = nodes_table.node(tgt_idx, i, "target");
            auto a = g.insert_arc(src, tgt);

            if (verbose_mode)
              std::cout << " " << src_idx << "--" << tgt_idx << " ";

            load_arc(input, g, a);
            ah_runtime_error_if(input.fail())
              << "Failed to load arc " << i << " data from text stream";

            if (verbose_mode)
              std::cout << std::endl;
          }
      }
    catch (...)
      {
        nodes_table.remove_from(g);
        throw;
      }

    if (verbose_mode)
      std::cout << " done " << std::endl << std::endl;
  }

private:

  /** @brief The nodes that a load has read, by their index in the stream.

      The count of the stream is not trusted to reserve memory: it reserves
      for Max_Reserved nodes at most, and grows beyond as the nodes are
      read; the indices of the arcs are checked against the nodes read.
  */
  class Loaded_Nodes
  {
    static constexpr size_t Max_Reserved = size_t(1) << 20;

    DynArray<typename GT::Node*> table;
    size_t reserved = 0;
    size_t num_loaded = 0;

  public:

    /// Reserve for `num_nodes` nodes, the count of the stream, or
    /// Max_Reserved if it is greater.
    explicit Loaded_Nodes(const size_t num_nodes)
      : reserved(std::min(num_nodes, Max_Reserved))
    {
      if (reserved > 0)
        table.reserve(0, reserved - 1);
    }

    /// Insert the node `p`, loaded, into `g`, as the node of the next index.
    void add(GT & g, std::unique_ptr<typename GT::Node> p)
    {
      // The entry first: a node of the graph is always in the table
      typename GT::Node * & slot =
        num_loaded < reserved ? table.access(num_loaded) : table.touch(num_loaded);
      slot = g.insert_node(p.release());
      ++num_loaded;
    }

    /// The node of index `idx` of the stream, an end of the arc `i`.
    /// @throw std::runtime_error if `idx` is not the index of a node read
    typename GT::Node * node(const int idx, const size_t i, const char * end) const
    {
      // A negative idx is a size_t beyond num_loaded too
      if (static_cast<size_t>(idx) >= num_loaded) [[unlikely]]
        throw_invalid_index(idx, i, end);
      return table(idx);
    }

  private:

    // Apart, so that node() stays small enough to be inlined in the loads
    [[noreturn, gnu::noinline, gnu::cold]]
    void throw_invalid_index(const int idx, const size_t i, const char * end) const
    {
      ah_runtime_error() << "Invalid " << end << " index " << idx << " of arc "
                         << i << ": the stream has " << num_loaded << " nodes";
    }

  public:

    /// Remove from `g` the nodes read, with their arcs: a load failed.
    void remove_from(GT & g)
    {
      for (size_t i = 0; i < num_loaded; ++i)
        g.remove_node(table(i));
    }
  };

public:
};

} // namespace Aleph

// Global namespace compatibility
using Aleph::IO_Graph;
using Aleph::Dft_Store_Node;
using Aleph::Dft_Store_Arc;
using Aleph::Dft_Load_Node;
using Aleph::Dft_Load_Arc;

#endif // IO_GRAPH_H
