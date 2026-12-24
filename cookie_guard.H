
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


/** @file cookie_guard.H
 *  @brief RAII guards for graph node/arc cookies.
 *
 *  This file provides RAII-style guards for managing cookies in graph
 *  algorithms. Cookies are temporary void* fields in nodes and arcs
 *  used by algorithms to store intermediate data.
 *
 *  Two main utilities are provided:
 *
 *  - **Cookie_Guard**: Automatically clears all cookies when the guard
 *    goes out of scope. Useful for exception safety - ensures cookies
 *    are cleaned even if an exception is thrown. It clears every cookie,
 *    also one that another algorithm had left there.
 *
 *  - **Cookie_Saver**: Saves current cookie values and restores them
 *    when the guard goes out of scope. Useful when an algorithm needs
 *    to temporarily use cookies without destroying data from a previous
 *    algorithm, as a mapping to a copy of the graph.
 *
 *  @par Example - Cookie_Guard (cleanup on exit)
 *  @code
 *  template <class GT>
 *  void my_algorithm(GT & g)
 *  {
 *    Array<My_Data> data = Array<My_Data>::create(g.get_num_nodes());
 *    Cookie_Guard<GT> guard(g);  // will clear cookies on exit
 *
 *    // Use cookies for algorithm...
 *    size_t i = 0;
 *    g.for_each_node([&data, &i] (auto p) { NODE_COOKIE(p) = &data(i++); });
 *
 *    // ... algorithm logic that might throw ...
 *
 *  } // guard destructor clears all cookies, before data goes
 *  @endcode
 *
 *  @par Example - Cookie_Saver (preserve and restore)
 *  @code
 *  template <class GT>
 *  void nested_algorithm(GT & g)
 *  {
 *    Array<Temp_Data> data = Array<Temp_Data>::create(g.get_num_nodes());
 *
 *    // Another algorithm already stored data in cookies
 *    Cookie_Saver<GT> saver(g);  // saves current cookies
 *
 *    // Now we can use cookies freely
 *    size_t i = 0;
 *    g.for_each_node([&data, &i] (auto p) { NODE_COOKIE(p) = &data(i++); });
 *
 *    // ... do work that might throw ...
 *
 *  } // saver destructor restores original cookies, before data goes
 *  @endcode
 *
 *  Both take, instead of the flags, a function to call on each node and
 *  one to call on each arc, for cookies that own what they point to: see
 *  the warning of those constructors, which call the functions on every
 *  cookie that they find.
 *
 *  @ingroup Graphs
 *  @author Leandro Rabindranath León
 */

#ifndef COOKIE_GUARD_H
#define COOKIE_GUARD_H

#include <cstddef>
#include <functional>
#include <memory>
#include <type_traits>
#include <vector>
#include <utility>
#include <tpl_graph.H>

namespace Aleph {

/// What the guards of the cookies of a graph need of their arguments
namespace cookie_guard_detail
{
  /// A function for the items of a graph, its nodes or its arcs: a
  /// callable that takes a pointer to an Item. F may be a reference: what
  /// counts is the copy that a guard keeps
  template <class F, class Item>
  concept Item_Function = std::is_invocable_v<std::decay_t<F> &, Item *>;

  /// An Item_Function, or `nullptr` for none
  template <class F, class Item>
  concept Optional_Item_Function = std::is_null_pointer_v<std::decay_t<F>> or Item_Function<F, Item>;

  /// A function that may be taken for a flag: it converts to `bool`,
  /// through a pointer to a function. That conversion does not go on to
  /// `int`; those of a number and of a class with an `operator bool` do
  template <class F>
  concept Function_As_Flag = std::is_convertible_v<F, bool> and not std::is_convertible_v<F, int>
    and (std::is_function_v<std::remove_pointer_t<std::decay_t<F>>>
         or requires { &std::decay_t<F>::operator(); });

  /// What can only be a flag in the place of the items of type Item
  template <class F, class Item>
  concept Only_A_Flag = not Optional_Item_Function<F, Item> and std::is_convertible_v<F, bool>;

  /// The arguments for the nodes and for the arcs make a guard take a
  /// function for a flag: one of them is such a function, and one of them,
  /// the same or the other, can only be a flag
  template <class NF, class Node, class AF, class Arc>
  concept Function_Taken_For_A_Flag = (Function_As_Flag<NF> or Function_As_Flag<AF>)
    and (Only_A_Flag<NF, Node> or Only_A_Flag<AF, Arc>);
} // namespace cookie_guard_detail

/** @brief RAII guard that clears graph cookies on destruction.
 *
 *  This class provides automatic cleanup of node and arc cookies
 *  when the guard goes out of scope. This is essential for exception
 *  safety in graph algorithms.
 *
 *  @tparam GT Graph type (must have Node and Arc types with cookies).
 *
 *  @warning The guard sets to `nullptr` every cookie that it guards, also
 *           one that was there before it, as a mapping to a copy of the
 *           graph. To give back the cookies that were there, use
 *           Cookie_Saver.
 *
 *  @par Thread Safety
 *  Not thread-safe. Each thread should use its own guard.
 *
 *  @ingroup Graphs
 *  @author Leandro Rabindranath León
 */
template <class GT>
class Cookie_Guard
{
public:
  using Node = typename GT::Node;
  using Arc = typename GT::Arc;

  /// Signature for custom node cookie deleter
  using Node_Deleter = std::function<void(Node*)>;
  
  /// Signature for custom arc cookie deleter
  using Arc_Deleter = std::function<void(Arc*)>;

private:
  GT * graph; // a pointer, and not a reference, for the move assignment
  bool clear_nodes;
  bool clear_arcs;
  Node_Deleter node_deleter;
  Arc_Deleter arc_deleter;
  bool active;

public:
  /** @brief Construct a cookie guard for the given graph.
   *
   *  @param g Graph to guard (const_cast applied - cookies are mutable).
   *  @param _clear_nodes Whether to clear node cookies (default: true).
   *  @param _clear_arcs Whether to clear arc cookies (default: true).
   */
  Cookie_Guard(const GT & g, bool _clear_nodes = true, bool _clear_arcs = true) noexcept
    : graph(const_cast<GT *>(std::addressof(g))), clear_nodes(_clear_nodes), clear_arcs(_clear_arcs),
      node_deleter(nullptr), arc_deleter(nullptr), active(true)
  {}

  /** @brief Construct with custom deleters for cookie data.
   *
   *  Use this constructor when cookies point to dynamically allocated
   *  data that needs to be freed. The cookies of the arcs are cleared only
   *  if `ad` is given.
   *
   *  @warning The deleters are called on every node, and on every arc,
   *           whatever its cookie has. If the cookies had something before
   *           the guard, as a mapping to a copy of the graph, and an
   *           exception leaves before the algorithm has written all of
   *           its own, the deleters free what the algorithm did not
   *           allocate. Set the cookies to `nullptr` first, as the example
   *           does, with a deleter that takes a `nullptr`.
   *
   *  @param g Graph to guard (const_cast applied - cookies are mutable).
   *  @param nd Node deleter function (called for each node before clearing).
   *  @param ad Arc deleter function (called for each arc before clearing).
   *
   *  @par Example
   *  @code
   *  g.reset_cookie_nodes(); // nothing of another algorithm for the deleters
   *  g.reset_cookie_arcs();
   *  Cookie_Guard<GT> guard(g,
   *    [](Node* p) { delete static_cast<MyNodeData*>(NODE_COOKIE(p)); },
   *    [](Arc* a) { delete static_cast<MyArcData*>(ARC_COOKIE(a)); }
   *  );
   *  @endcode
   */
  Cookie_Guard(const GT & g, Node_Deleter nd, Arc_Deleter ad = nullptr) noexcept
    : graph(const_cast<GT *>(std::addressof(g))), clear_nodes(true), clear_arcs(ad != nullptr),
      node_deleter(std::move(nd)), arc_deleter(std::move(ad)), active(true)
  {}

  /** @brief Construct with deleters given as any callables.
   *
   *  The same as the constructor that takes a `Node_Deleter` and an
   *  `Arc_Deleter`, with its warning, for a lambda, a function or a
   *  function object given as it is: a lambda without captures and a
   *  pointer to a function convert also to `bool`, and without this
   *  overload the first one would be ambiguous between the two other
   *  constructors and the second one would be taken for a flag.
   *
   *  @tparam ND Callable with a `Node *`, that can be copied.
   *  @tparam AD Callable with an `Arc *`, that can be copied, or
   *             `std::nullptr_t`.
   *  @param g Graph to guard (const_cast applied - cookies are mutable).
   *  @param nd Node deleter (called for each node before clearing).
   *  @param ad Arc deleter (called for each arc before clearing), or
   *            `nullptr` to leave the cookies of the arcs.
   *  @throw std::bad_alloc If there is no memory to keep a deleter.
   */
  template <cookie_guard_detail::Item_Function<Node> ND,
            cookie_guard_detail::Optional_Item_Function<Arc> AD = std::nullptr_t>
  Cookie_Guard(const GT & g, ND && nd, AD && ad = nullptr)
    : Cookie_Guard(g, Node_Deleter(std::forward<ND>(nd)), Arc_Deleter(std::forward<AD>(ad)))
  {}

  /** @brief Not a flag: a function that would be taken for one.
   *
   *  A pointer to a function and a lambda without captures convert to
   *  `bool`. Without this overload, one would be taken for the flag `true`
   *  and never called in two cases: if it cannot be called with a
   *  `Node *`, in the place of the nodes, or with an `Arc *`, in that of
   *  the arcs; and if it can, but the other argument is a flag. To leave
   *  the cookies of the arcs, give the function of the nodes alone.
   *
   *  @tparam ND What is given for the nodes.
   *  @tparam AD What is given for the arcs.
   */
  template <class ND, class AD = std::nullptr_t>
    requires cookie_guard_detail::Function_Taken_For_A_Flag<ND, Node, AD, Arc>
  Cookie_Guard(const GT &, ND &&, AD && = nullptr) = delete;

  /// Copying disabled
  Cookie_Guard(const Cookie_Guard &) = delete;
  Cookie_Guard & operator=(const Cookie_Guard &) = delete;

  /// Move construction transfers ownership
  Cookie_Guard(Cookie_Guard && other) noexcept
    : graph(other.graph), clear_nodes(other.clear_nodes),
      clear_arcs(other.clear_arcs), node_deleter(std::move(other.node_deleter)),
      arc_deleter(std::move(other.arc_deleter)), active(other.active)
  {
    other.active = false;
  }

  /** @brief Move assignment: finishes its own job and takes that of `other`.
   *
   *  A guard that still has its job to do clears now the cookies of its
   *  graph, with its own deleters, as its destructor would. Then it takes
   *  the graph, the flags, the deleters and the job of `other`, which is
   *  left released.
   *
   *  The exception is two jobs to do on the same graph: nothing is cleared
   *  now, since the code between the two guards may be using the cookies,
   *  and at the end they are cleared as `other` was told to.
   *
   *  @param other Guard whose job this one takes.
   *  @return This guard.
   *  @note A deleter that throws ends the program, as in the destructor.
   */
  Cookie_Guard & operator=(Cookie_Guard && other) noexcept
  {
    if (this == &other)
      return *this;

    if (not (other.active and other.graph == graph))
      clear_now(); // its own job, if it has not done it

    graph = other.graph;
    clear_nodes = other.clear_nodes;
    clear_arcs = other.clear_arcs;
    node_deleter = std::move(other.node_deleter);
    arc_deleter = std::move(other.arc_deleter);
    active = other.active;
    other.active = false;
    return *this;
  }

  /** @brief Release the guard without clearing cookies.
   *
   *  Call this if you want to keep the cookies after the guard
   *  goes out of scope (e.g., algorithm completed successfully
   *  and results are stored in cookies).
   */
  void release() noexcept
  {
    active = false;
  }

  /** @brief Manually trigger cleanup now.
   *
   *  Clears cookies immediately and deactivates the guard.
   */
  void clear_now()
  {
    if (not active)
      return;

    if (clear_nodes)
      {
        for (auto it = graph->get_node_it(); it.has_curr(); it.next_ne())
          {
            Node * p = it.get_curr();
            if (node_deleter)
              node_deleter(p);
            NODE_COOKIE(p) = nullptr;
          }
      }

    if (clear_arcs)
      {
        for (auto it = graph->get_arc_it(); it.has_curr(); it.next_ne())
          {
            Arc * a = it.get_curr();
            if (arc_deleter)
              arc_deleter(a);
            ARC_COOKIE(a) = nullptr;
          }
      }

    active = false;
  }

  /** @brief Destructor - clears cookies if guard is still active. */
  ~Cookie_Guard()
  {
    clear_now();
  }
};


/** @brief Whether some node of a graph has a cookie.
 *
 *  A procedure that works with the cookies of the nodes, and that gives
 *  back the ones that they had, has nothing to keep if no node has one: to
 *  clear them at the end gives them back, without the array that a
 *  Cookie_Saver reserves for them, with an entry for each node.
 *
 *  @tparam GT Graph type.
 *  @param g The graph.
 *  @return true if the cookie of some node of g is not nullptr.
 *
 *  @ingroup Graphs
 */
template <AlephGraph GT>
bool has_node_cookie(const GT & g)
{
  for (Node_Iterator<GT> it(g); it.has_curr(); it.next_ne())
    if (NODE_COOKIE(it.get_curr()) != nullptr)
      return true;
  return false;
}


/** @brief RAII guard that saves and restores graph cookies.
 *
 *  This class saves the current cookie values when constructed and
 *  restores them when destroyed. Useful when an algorithm needs to
 *  temporarily use cookies without losing data from a previous algorithm.
 *
 *  @tparam GT Graph type (must have Node and Arc types with cookies).
 *
 *  @warning This class stores pointers to the original cookie values.
 *           If the graph structure changes (nodes/arcs added/removed)
 *           between save and restore, behavior is undefined.
 *
 *  @par Thread Safety
 *  Not thread-safe. Each thread should use its own saver.
 *
 *  @ingroup Graphs
 *  @author Leandro Rabindranath León
 */
template <class GT>
class Cookie_Saver
{
public:
  using Node = typename GT::Node;
  using Arc = typename GT::Arc;

  /// Signature for custom cleanup of temporary node cookies
  using Node_Cleanup = std::function<void(Node*)>;
  
  /// Signature for custom cleanup of temporary arc cookies
  using Arc_Cleanup = std::function<void(Arc*)>;

private:
  GT * graph; // a pointer, and not a reference, for the move assignment
  std::vector<std::pair<Node*, void*>> saved_node_cookies;
  std::vector<std::pair<Arc*, void*>> saved_arc_cookies;
  bool save_nodes;
  bool save_arcs;
  Node_Cleanup node_cleanup;
  Arc_Cleanup arc_cleanup;
  bool active;

public:
  /** @brief Construct a cookie saver for the given graph.
   *
   *  Immediately saves all current cookie values.
   *
   *  @param g Graph to save cookies from (const_cast applied - cookies are mutable).
   *  @param _save_nodes Whether to save node cookies (default: true).
   *  @param _save_arcs Whether to save arc cookies (default: true).
   */
  Cookie_Saver(const GT & g, bool _save_nodes = true, bool _save_arcs = true)
    : graph(const_cast<GT *>(std::addressof(g))), save_nodes(_save_nodes), save_arcs(_save_arcs),
      node_cleanup(nullptr), arc_cleanup(nullptr), active(true)
  {
    save_cookies();
  }

  /** @brief Construct with custom cleanup for temporary cookies.
   *
   *  Use this when your algorithm allocates data in cookies that
   *  needs to be freed before restoring the original cookies. The cookies
   *  of the arcs are saved only if `ac` is given.
   *
   *  @warning The cleanup functions are called on every node, and on every
   *           arc, whatever its cookie has then. If an exception leaves
   *           before the algorithm has written all of its cookies, the
   *           functions free the ones that the saver found, which it then
   *           puts back. Set the cookies to `nullptr` once they are saved,
   *           as the example does, with a function that takes a `nullptr`.
   *
   *  @param g Graph to save cookies from (const_cast applied - cookies are mutable).
   *  @param nc Node cleanup function (called before restoring).
   *  @param ac Arc cleanup function (called before restoring).
   *  @throw std::bad_alloc If there is no memory to save the cookies.
   *
   *  @par Example
   *  @code
   *  Cookie_Saver<GT> saver(g,
   *    [](Node* p) { delete static_cast<TempData*>(NODE_COOKIE(p)); },
   *    nullptr  // no arc cleanup needed
   *  );
   *  g.reset_cookie_nodes(); // saved: nothing of another algorithm for the cleanup
   *  @endcode
   */
  Cookie_Saver(const GT & g, Node_Cleanup nc, Arc_Cleanup ac = nullptr)
    : graph(const_cast<GT *>(std::addressof(g))), save_nodes(true), save_arcs(ac != nullptr),
      node_cleanup(std::move(nc)), arc_cleanup(std::move(ac)), active(true)
  {
    save_cookies();
  }

  /** @brief Construct with cleanup functions given as any callables.
   *
   *  The same as the constructor that takes a `Node_Cleanup` and an
   *  `Arc_Cleanup`, with its warning, for a lambda, a function or a
   *  function object given as it is: a lambda without captures and a
   *  pointer to a function convert also to `bool`, and without this
   *  overload the first one would be ambiguous between the two other
   *  constructors and the second one would be taken for a flag.
   *
   *  @tparam NC Callable with a `Node *`, that can be copied.
   *  @tparam AC Callable with an `Arc *`, that can be copied, or
   *             `std::nullptr_t`.
   *  @param g Graph to save cookies from (const_cast applied - cookies are mutable).
   *  @param nc Node cleanup (called before restoring).
   *  @param ac Arc cleanup (called before restoring), or `nullptr` to
   *            leave the cookies of the arcs.
   *  @throw std::bad_alloc If there is no memory to keep a function or to
   *         save the cookies.
   */
  template <cookie_guard_detail::Item_Function<Node> NC,
            cookie_guard_detail::Optional_Item_Function<Arc> AC = std::nullptr_t>
  Cookie_Saver(const GT & g, NC && nc, AC && ac = nullptr)
    : Cookie_Saver(g, Node_Cleanup(std::forward<NC>(nc)), Arc_Cleanup(std::forward<AC>(ac)))
  {}

  /** @brief Not a flag: a function that would be taken for one.
   *
   *  A pointer to a function and a lambda without captures convert to
   *  `bool`. Without this overload, one would be taken for the flag `true`
   *  and never called in two cases: if it cannot be called with a
   *  `Node *`, in the place of the nodes, or with an `Arc *`, in that of
   *  the arcs; and if it can, but the other argument is a flag. To leave
   *  the cookies of the arcs, give the function of the nodes alone.
   *
   *  @tparam NC What is given for the nodes.
   *  @tparam AC What is given for the arcs.
   */
  template <class NC, class AC = std::nullptr_t>
    requires cookie_guard_detail::Function_Taken_For_A_Flag<NC, Node, AC, Arc>
  Cookie_Saver(const GT &, NC &&, AC && = nullptr) = delete;

  /// Copying disabled
  Cookie_Saver(const Cookie_Saver &) = delete;
  Cookie_Saver & operator=(const Cookie_Saver &) = delete;

  /// Move construction transfers ownership
  Cookie_Saver(Cookie_Saver && other) noexcept
    : graph(other.graph),
      saved_node_cookies(std::move(other.saved_node_cookies)),
      saved_arc_cookies(std::move(other.saved_arc_cookies)),
      save_nodes(other.save_nodes), save_arcs(other.save_arcs),
      node_cleanup(std::move(other.node_cleanup)),
      arc_cleanup(std::move(other.arc_cleanup)),
      active(other.active)
  {
    other.active = false;
  }

  /** @brief Move assignment: restores its own graph and takes the job of `other`.
   *
   *  A saver that still has its cookies to give back restores them now,
   *  after its cleanup functions, as its destructor would. Then it takes
   *  the graph, the saved cookies, the cleanup functions and the job of
   *  `other`, which is left without it: at the end, the cleanup functions
   *  of `other` run on the graph of `other`, and what `other` saved goes
   *  back.
   *
   *  @warning With two savers of the same graph, assign to the one that was
   *           built last, as in `inner = std::move(outer)`: the cookies go
   *           back in the reverse order, and at the end each item has the
   *           one that it had before both. In `outer = std::move(inner)`,
   *           this saver first gives back the cookies of the caller, the
   *           cleanup functions of `inner` run then on them, and what goes
   *           back at the end is what `inner` found, the work of `outer`.
   *
   *  @param other Saver whose job this one takes.
   *  @return This saver.
   *  @note A cleanup function that throws ends the program, as in the
   *        destructor.
   */
  Cookie_Saver & operator=(Cookie_Saver && other) noexcept
  {
    if (this != &other)
      {
        restore_now();
        graph = other.graph;
        saved_node_cookies = std::move(other.saved_node_cookies);
        saved_arc_cookies = std::move(other.saved_arc_cookies);
        save_nodes = other.save_nodes;
        save_arcs = other.save_arcs;
        node_cleanup = std::move(other.node_cleanup);
        arc_cleanup = std::move(other.arc_cleanup);
        active = other.active;
        other.active = false;
      }
    return *this;
  }

  /** @brief Discard saved cookies without restoring.
   *
   *  Call this if you want to keep the new cookie values instead
   *  of restoring the original ones.
   */
  void discard() noexcept
  {
    active = false;
    saved_node_cookies.clear();
    saved_arc_cookies.clear();
  }

  /** @brief Manually restore cookies now.
   *
   *  Restores original cookies immediately and deactivates the saver.
   */
  void restore_now()
  {
    if (not active)
      return;

    // First, cleanup current (temporary) cookies if cleanup function provided
    if (node_cleanup)
      {
        for (auto it = graph->get_node_it(); it.has_curr(); it.next_ne())
          node_cleanup(it.get_curr());
      }

    if (arc_cleanup)
      {
        for (auto it = graph->get_arc_it(); it.has_curr(); it.next_ne())
          arc_cleanup(it.get_curr());
      }

    // Restore saved cookies
    for (auto & [node, cookie] : saved_node_cookies)
      NODE_COOKIE(node) = cookie;

    for (auto & [arc, cookie] : saved_arc_cookies)
      ARC_COOKIE(arc) = cookie;

    active = false;
    saved_node_cookies.clear();
    saved_arc_cookies.clear();
  }

  /** @brief Get access to saved node cookies.
   *
   *  @return Const reference to vector of (node, saved_cookie) pairs.
   */
  [[nodiscard]] const std::vector<std::pair<Node*, void*>> & 
  get_saved_node_cookies() const noexcept
  {
    return saved_node_cookies;
  }

  /** @brief Get access to saved arc cookies.
   *
   *  @return Const reference to vector of (arc, saved_cookie) pairs.
   */
  [[nodiscard]] const std::vector<std::pair<Arc*, void*>> & 
  get_saved_arc_cookies() const noexcept
  {
    return saved_arc_cookies;
  }

  /** @brief Destructor - restores cookies if saver is still active. */
  ~Cookie_Saver()
  {
    restore_now();
  }

private:
  void save_cookies()
  {
    if (save_nodes)
      {
        saved_node_cookies.reserve(graph->get_num_nodes());
        for (auto it = graph->get_node_it(); it.has_curr(); it.next_ne())
          {
            Node * p = it.get_curr();
            saved_node_cookies.emplace_back(p, NODE_COOKIE(p));
          }
      }

    if (save_arcs)
      {
        saved_arc_cookies.reserve(graph->get_num_arcs());
        for (auto it = graph->get_arc_it(); it.has_curr(); it.next_ne())
          {
            Arc * a = it.get_curr();
            saved_arc_cookies.emplace_back(a, ARC_COOKIE(a));
          }
      }
  }
};


/** @brief Convenience function to run an algorithm with automatic cookie cleanup.
 *
 *  Executes the given callable with automatic cookie cleanup on exit
 *  (whether normal return or exception).
 *
 *  @tparam GT Graph type.
 *  @tparam Func Callable type.
 *  @param g Graph to operate on.
 *  @param func Function/lambda to execute.
 *  @return Result of func().
 *
 *  @par Example
 *  @code
 *  auto result = with_clean_cookies(g, [&]() {
 *    // Algorithm that uses cookies...
 *    return compute_something(g);
 *  });
 *  @endcode
 *
 *  @ingroup Graphs
 *  @author Leandro Rabindranath León
 */
template <class GT, class Func>
auto with_clean_cookies(GT & g, Func && func) -> decltype(func())
{
  Cookie_Guard<GT> guard(g);
  return std::forward<Func>(func)();
}


/** @brief Convenience function to run an algorithm preserving existing cookies.
 *
 *  Executes the given callable, automatically saving cookies before
 *  and restoring them after (whether normal return or exception).
 *
 *  @tparam GT Graph type.
 *  @tparam Func Callable type.
 *  @param g Graph to operate on.
 *  @param func Function/lambda to execute.
 *  @return Result of func().
 *
 *  @par Example
 *  @code
 *  // Cookies already contain important data from previous algorithm
 *  auto result = with_saved_cookies(g, [&]() {
 *    // Temporary algorithm that uses cookies...
 *    return compute_temporary(g);
 *  });
 *  // Original cookies are restored
 *  @endcode
 *
 *  @ingroup Graphs
 *  @author Leandro Rabindranath León
 */
template <class GT, class Func>
auto with_saved_cookies(GT & g, Func && func) -> decltype(func())
{
  Cookie_Saver<GT> saver(g);
  return std::forward<Func>(func)();
}


/** @brief Generic RAII scope guard for cleanup operations on graphs.
 *
 *  Executes a cleanup function when the guard goes out of scope,
 *  unless explicitly released. Useful for ensuring cleanup happens
 *  even if exceptions occur.
 *
 *  @tparam GT Graph type.
 *  @tparam Cleanup Callable type for cleanup (e.g., lambda, functor).
 *
 *  @par Example
 *  @code
 *  // Initialize graph cookies
 *  init_algorithm(g);
 *
 *  // Guard ensures cleanup even if exception occurs
 *  Scope_Guard guard(g, [](const GT & graph) {
 *    uninit_algorithm(graph);
 *  });
 *
 *  // ... algorithm code that might throw ...
 *
 *  // Destructor calls uninit_algorithm(g) automatically
 *  @endcode
 *
 *  @ingroup Graphs
 *  @author Leandro Rabindranath León
 */
template <class GT, class Cleanup>
class Scope_Guard
{
  const GT & graph;
  Cleanup cleanup_fn;
  bool active;

public:
  /** @brief Construct a scope guard.
   *
   *  @param g Graph to pass to cleanup function.
   *  @param cleanup Function to call on destruction.
   */
  Scope_Guard(const GT & g, Cleanup cleanup)
    : graph(g), cleanup_fn(std::move(cleanup)), active(true)
  {}

  /// Copying disabled
  Scope_Guard(const Scope_Guard &) = delete;
  Scope_Guard & operator=(const Scope_Guard &) = delete;

  /// Move construction transfers ownership
  Scope_Guard(Scope_Guard && other) noexcept
    : graph(other.graph), cleanup_fn(std::move(other.cleanup_fn)),
      active(other.active)
  {
    other.active = false;
  }

  /** @brief Destructor - calls cleanup function if still active. */
  ~Scope_Guard()
  {
    if (active)
      cleanup_fn(graph);
  }

  /** @brief Release the guard without calling cleanup.
   *
   *  Use this if cleanup was performed manually or is no longer needed.
   */
  void release() noexcept { active = false; }

  /** @brief Check if guard is still active. */
  [[nodiscard]] bool is_active() const noexcept { return active; }

  /** @brief Execute cleanup immediately and deactivate.
   *
   *  Safe to call multiple times - only first call executes cleanup.
   */
  void cleanup_now()
  {
    if (active)
      {
        cleanup_fn(graph);
        active = false;
      }
  }
};

/// Deduction guide for Scope_Guard
template <class GT, class Cleanup>
Scope_Guard(const GT &, Cleanup) -> Scope_Guard<GT, Cleanup>;


} // end namespace Aleph

#endif // COOKIE_GUARD_H

