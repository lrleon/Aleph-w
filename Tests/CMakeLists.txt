cmake_minimum_required(VERSION 3.18)

project(Aleph-Tests CXX)

# Compile the tests with the standard of the build (ALEPH_CXX_STANDARD, or a
# CMAKE_CXX_STANDARD given to the root project), so that a C++23 build tests
# the headers under C++23. A standalone configure of this directory uses
# ALEPH_CXX_STANDARD if it is given, else C++20, the baseline of the library.
if(NOT DEFINED CMAKE_CXX_STANDARD)
    if(DEFINED ALEPH_CXX_STANDARD)
        set(CMAKE_CXX_STANDARD ${ALEPH_CXX_STANDARD})
    else()
        set(CMAKE_CXX_STANDARD 20)
    endif()
endif()
set(CMAKE_CXX_STANDARD_REQUIRED ON)
option(ALEPH_USE_LIBCXX "Use libc++ when compiling with Clang" OFF)

# Compiler flags
#
# MSVC (cl and clang-cl, both with MSVC == TRUE) rejects GNU-style flags
# such as -Wextra with hard errors (D8021), and clang-cl maps -Wall to
# MSVC /Wall (~ -Weverything), which breaks the fetched GoogleTest build
# (it compiles with -WX). Mirror the per-frontend split of the root
# CMakeLists here for standalone configures.
if(MSVC)
    set(WARN_FLAGS "/W3")
    # /bigobj: a large test, as ah-dry or noexcept_contract_test, exceeds the
    # default limit of sections of an object file (fatal error C1128)
    set(COMMON_FLAGS "-DMESSAGES -D_USE_MATH_DEFINES -DNOMINMAX /FIah-compat.H /bigobj")
else()
    set(WARN_FLAGS "-Wall -Wextra -Wcast-align -Wno-sign-compare -Wno-write-strings -Wno-parentheses")
    set(COMMON_FLAGS "-DMESSAGES -D_GLIBCXX__PTHREADS -D_REENTRANT")
endif()
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    set(COMMON_FLAGS "${COMMON_FLAGS} -D__extern_always_inline=\"extern __always_inline\"")
endif()

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR
   AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang"
   AND ALEPH_USE_LIBCXX)
    add_compile_options(-stdlib=libc++)
    add_link_options(-stdlib=libc++)
endif()

# Debug flags with sanitizers (optional)
option(ALEPH_USE_SANITIZERS "Enable address and undefined behavior sanitizers" OFF)
option(ALEPH_USE_MEMORY_SANITIZER "Enable Clang MemorySanitizer" OFF)
if(ALEPH_USE_SANITIZERS)
    if(ALEPH_USE_MEMORY_SANITIZER)
        message(FATAL_ERROR
            "ALEPH_USE_SANITIZERS and ALEPH_USE_MEMORY_SANITIZER are mutually exclusive")
    endif()
    # -DALEPH_NO_FLATTEN, as the root CMakeLists.txt passes it
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fsanitize=address,undefined -fno-omit-frame-pointer -g -DALEPH_NO_FLATTEN")
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -fsanitize=address,undefined -fno-omit-frame-pointer -g")
endif()

if(ALEPH_USE_MEMORY_SANITIZER AND
   CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang" OR NOT UNIX OR APPLE)
        message(FATAL_ERROR
            "ALEPH_USE_MEMORY_SANITIZER requires Clang on a non-Apple Unix host")
    endif()
    set(_ALEPH_MSAN_FLAGS
        "-fsanitize=memory -fsanitize-memory-track-origins=2 -fno-omit-frame-pointer -fPIE -g")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${_ALEPH_MSAN_FLAGS}")
    set(CMAKE_EXE_LINKER_FLAGS
        "${CMAKE_EXE_LINKER_FLAGS} ${_ALEPH_MSAN_FLAGS} -pie")
endif()

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${WARN_FLAGS} ${COMMON_FLAGS}")
if(MSVC)
    # Keep CMake's default /Od /Zi /RTC1; -g3/-O0 are GNU-only.
    set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -DDEBUG")
else()
    set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -DDEBUG -O0 -g3")
endif()

# Include parent directory for Aleph headers
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/..)

if(NOT TARGET Aleph)
    set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(BUILD_EXAMPLES ON CACHE BOOL "" FORCE)
    add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/.. ${CMAKE_CURRENT_BINARY_DIR}/aleph)
endif()

# Link directory for Aleph library
link_directories(${CMAKE_CURRENT_SOURCE_DIR}/..)

# Enable CTest - must be called before any add_test()
enable_testing()

# Include GoogleTest module for gtest_discover_tests()
include(GoogleTest)

# When this directory is configured standalone (without the root
# CMakeLists setting ALEPH_SYSTEM_LIBS), define the same defaults here so
# that tests depending on Aleph's transitive libraries link correctly.
if(NOT DEFINED ALEPH_SYSTEM_LIBS)
    if(WIN32)
        set(_ALEPH_PTHREAD "")
        set(_ALEPH_LIBM "")
    else()
        set(_ALEPH_PTHREAD pthread)
        set(_ALEPH_LIBM m)
    endif()
    set(_ALEPH_X11_LIBS "")
    if(NOT WIN32)
        find_package(X11)
        if(X11_FOUND)
            set(_ALEPH_X11_LIBS ${X11_LIBRARIES})
        endif()
    endif()
    # GSL, as ALEPH_WITH_GSL of the root CMakeLists, ON by default
    set(_ALEPH_GSL_LIBS "")
    if(NOT DEFINED ALEPH_WITH_GSL OR ALEPH_WITH_GSL)
        set(_ALEPH_GSL_LIBS gsl gslcblas)
    endif()
    set(ALEPH_SYSTEM_LIBS
        gmpxx
        gmp
        ${_ALEPH_PTHREAD}
        mpfr
        ${_ALEPH_GSL_LIBS}
        ${_ALEPH_LIBM}
        ${_ALEPH_X11_LIBS}
        Threads::Threads)
endif()

# MemorySanitizer requires every participating runtime to be instrumented.
# Keep this configuration intentionally narrow and independent of a possibly
# prebuilt GoogleTest so it reports only the Regular_Polygon state regression.
if(ALEPH_USE_MEMORY_SANITIZER)
    add_executable(regular_polygon_msan_probe
        regular_polygon_msan_probe.cc)
    target_link_libraries(regular_polygon_msan_probe PRIVATE
        Aleph
        ${ALEPH_SYSTEM_LIBS}
    )
    add_test(
        NAME MemorySanitizer.RegularPolygonDefaultState
        COMMAND regular_polygon_msan_probe
    )
    add_custom_target(aleph_build_tests
        DEPENDS regular_polygon_msan_probe)
    add_custom_target(aleph_check
        COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure
        DEPENDS aleph_build_tests)
    message(STATUS "Configured Aleph-w MemorySanitizer probe")
    return()
endif()

# Phase 26 — libFuzzer targets (opt-in via ALEPH_BUILD_FUZZERS, Clang-only).
# They do not use GoogleTest, so register them before the GoogleTest gate:
# a fuzzing build must configure even when GoogleTest is unavailable.
add_subdirectory(fuzz)

# Allow automatically fetching GoogleTest if it is not present system-wide.
option(ALEPH_FETCH_GTEST "Download GoogleTest automatically when not found" ON)

# Find Google Test
find_package(GTest QUIET)

# If not found, try to fetch it via FetchContent (unless disabled).
if(NOT GTest_FOUND AND ALEPH_FETCH_GTEST)
    include(FetchContent)
    set(FETCHCONTENT_UPDATES_DISCONNECTED TRUE)
    message(STATUS "GoogleTest not found locally; fetching from upstream (set ALEPH_FETCH_GTEST=OFF to disable).")
    FetchContent_Declare(
        googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG v1.14.0
    )
    # On MSVC, GoogleTest must use the same CRT as the rest of the build
    # (/MD, the CMake default); otherwise linking fails with LNK2038.
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    set(BUILD_GMOCK ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)
    # FetchContent adds googletest as a subdirectory and defines the
    # GTest::* targets directly; it never installs a GTestConfig.cmake,
    # so find_package(GTest) would fail here.
    set(GTest_FOUND TRUE)
endif()

if(NOT GTest_FOUND)
    if(ALEPH_BUILD_FUZZERS)
        # A fuzzing build: the fuzz targets above are already registered.
        message(WARNING
            "GoogleTest was not found; configuring only the fuzz targets.")
        return()
    elseif(DEFINED ALEPH_ALLOW_TESTS_WITHOUT_GTEST AND ALEPH_ALLOW_TESTS_WITHOUT_GTEST)
        message(WARNING
            "GoogleTest was not found; skipping Aleph tests. "
            "Install GTest or set BUILD_TESTS=OFF to silence this warning.")
        return()
    else()
        message(FATAL_ERROR
            "GoogleTest is required to build Aleph tests. "
            "Install GTest (e.g. libgtest-dev), set GOOGLETEST to its path, "
            "or enable ALEPH_FETCH_GTEST.")
    endif()
endif()

# GoogleMock is not always installed alongside GTest. Some tests (e.g.
# ringfilecache.cc) require gmock headers. Detect availability and skip those
# targets if gmock is missing.
set(ALEPH_HAVE_GMOCK OFF)
if(TARGET GTest::gmock)
    set(ALEPH_HAVE_GMOCK ON)
elseif(EXISTS "/usr/include/gmock/gmock.h")
    set(ALEPH_HAVE_GMOCK ON)
elseif(DEFINED ENV{GOOGLETEST} AND EXISTS "$ENV{GOOGLETEST}/googlemock/include/gmock/gmock.h")
    set(ALEPH_HAVE_GMOCK ON)
endif()

# Note: You may need to set GOOGLETEST environment variable or specify the path
# export GOOGLETEST=/path/to/googletest
# or set it in CMake: cmake -DGOOGLETEST=/path/to/googletest ..

if(DEFINED ENV{GOOGLETEST})
    include_directories($ENV{GOOGLETEST}/googletest/include)
    include_directories($ENV{GOOGLETEST}/googlemock/include)
endif()

# List of all test programs from Imakefile
set(TEST_PROGRAMS
    array
    array_utils
    array_table_64_test
    array-it
    bitarray
    packed_matrix_test
    bloom-filter
    cuckoo-filter
    compact-cuckoo-filter
    quotient-filter
    compact-quotient-filter
    dynarray
    floyd
    karger
    union
    sort_utils
    memarray
    slinknc
    snodenc
    htlist
    dynlist
    strict_aliasing_test
    strict_aliasing_nodes_test
    strict_aliasing_heap_test
    strict_aliasing_cookie_test
    dlink
    dnode
    dyndlist
    arraystack
    fixedstack
    dynliststack
    arrayqueue
    dynlistqueue
    bin-node
    bin-node-utils
    ranked_tree_without_recursion_test
    treap_without_recursion_test
    balanced_split_join_test
    tree_without_recursion_test
    bin-node-xt
    splay-tree
    splay-tree-rk
    rb-tree
    file_b_map_test
    file_bplus_map_test
    dynsettree
    dynsethash
    rand-tree
    ranked_tree_position_64_test
    lin-hash
    bintree
    avl
    avl-rb-rk
    binheap
    tree-node
    odhash
    olhash
    dynsetohash
    hash-it
    ah-zip
    ah-functional
    ah-dry
    ah-dry-mixin_test
    tree-it
    al-domain
    al-vector
    al-matrix
    ah-arena
    ah-string-utils
    ah-stl-utils
    ahAlgo
    ah_init_guard
    ah-utils
    ah_cpp_compat_test
    ah_generator_test
    ah_random_test
    random_structures_test
    random_source_test
    tree_moves_test
    random_generators_test
    ran_array_test
    tpl_binNodeGenerators_test
    graph_traverse_generators_test
    ah_comb_generators_test
    ah_mdspan_test
    grid_test
    index-node
    sort_arrays
    primes
    generate_tree
    graph_visualization_test
    latex_floyd_test
    tpl_matgraph_test
    parse_utils_test
    compiler_source_test
    compiler_diagnostics_test
    compiler_token_test
    compiler_lexer_test
    compiler_ast_test
    compiler_parser_test
    compiler_parser_utils_test
    compiler_symbol_bindings_test
    compiler_module_resolver_test
    compiler_module_metadata_test
    compiler_module_linker_test
    compiler_module_binder_test
    compiler_module_name_table_test
    compiler_module_name_resolver_test
    compiler_module_name_diagnostics_test
    compiler_module_semantic_environment_test
    compiler_scope_test
    compiler_sema_test
    compiler_types_test
    compiler_constraints_test
    compiler_typed_sema_test
    compiler_hir_test
    compiler_builder_test
    compiler_line_frontend_test
    interpreter_runtime_test
    compiler_cfg_test
    compiler_ir_test
    compiler_dataflow_test
    ssa_test
    bytecode_test
    bytecode_interpreter_test
    compiler_backend_c_test
    compiler_driver_test
    compiler_generic_driver_test
    fixedqueue
    randomqueue
    slink
    snode
    slist
    dynslist
    arrayheap
    arrayheap_algos
    dynarrayheap
    ringfilecache
    warshall_test
    tpl_indexArc_test
    tpl_dynarray_set_test
    random_graph
    tarjan_test
    test_bellman_ford
    test_dijkstra
    test_kosaraju
    test_filter_iterator
    dynset_tree_test
    ah-comb
    ah-convert
    polygon_test
    polynomial_test
    parse_csv_test
    line_test
    mat_latex_path_test
    io_graph_test
    huffman_btreepic_test
    btreepic_avl_test
    stat_utils_test
    ah_parallel_test
    topological_sort_test
    huffman
    adaptive_huffman_test
	    test_tpl_hash_macros
	    bipartite_test
	    dlink_test
	    ah_iterator_test
	    tpl_graph_utils_test
	    tpl_test_cycle
    tpl_spanning_tree_test
    tpl_components_test
    ah-stl-zip_test
    ah-zip-utils_test
    ah-stl-functional_test
    ah-uni-functional_test
    ah_date_test
    ah_mem_test
    ah_msg_test
    load_digraph_test
    test_al_vector
    archeap_test
    al_matrix_test
    al_concepts_test
    cut_nodes_test
    graph_indexes_test
    graph_scenarios_test
    graph_stress_test
    tpl_net_test
    net_sup_dem_test
    tpl_netcost_test
    net_far_magnitude_test
    net_wide_sum_test
    tpl_multicommodity_test
    tpl_kgraph_test
    tpl_agraph_test
    test_kruskal
    prim_test
    tpl_sgraph_test
    tpl_graph_test
    Simplex_test
    simplex_exhaustive_test
    prefix_tree_test
    skiplist_test
    dynskiplist_test
    dynmat_test
    dynmapohash_test
    ah-map-arena_test
    ahSingleton_test
    ah_signal_test
    ah_arena_test
    ah_stdc_utils_test
    tpl_dynMapTree_test
    euclidian_graph_common_test
    future_utils_test
    fibonacci_heap_test
    quadtree_test
    container_edge_cases_test
    netcapgraph_test
    tdrbtree_test
    tdrbtreerk_test
    htdrbtreerk_test
    hash_call_forms_test
    hash_equal_keys_test
    hash_fct_test
    hash_key_length_test
    jsw_init_test
    hash_restriction_test
    hash_statistical_test
    hash_validation_test
    point_test
    segment_test
    ranges_iterator_test
    ah_ranges_test
    eepicgeom_test
    ahSort_test
    cookie_guard_test
    pointer_table_test
    graph_functional_test
    johnson_test
    k_shortest_paths_test
    min_mean_cycle_test
    howard_min_mean_cycle_test
    howard_fallback_memory_test
    negative_cycles_test
    bounded_negative_cycle_test
    short_negative_cycle_test
    negative_cycles_numeric_test
    negative_cycles_market_test
    planarity_test
    graph_copy_test
    thread_pool_test
    worker_pool_test
    q_consumer_threads_test
    concurrency_test_utils_test
    mpsc_queue_test
    concurrent_hash_map_test
    persistent_hash_map_test
    radix_tree_test
    rope_test
    patricia_trie_test
    persistent_treap_test
    persistent_vector_test
    r_tree_test
    r_star_tree_test
    timeoutQueue_test
    graph_traverse_test
    test_ah_errors
    dynliststack_test
    tpl_dynListQueue
    tpl_dynListStack
    astar_test
    tpl_maxflow_test
    net_utils_test
    tpl_mincost_test
    net_apps_test
    random_network_generator_test
    eulerian_test
    hamiltonian_test
    tpl_dynLhash_test
    tpl_random_queue_test
    rb_tree_test
    treap_test
    random_tree_test
    streaming_algorithms_test
    math_nt_test
    fft_test
    two_sat_test
    random_net_test
    euclidian_graph_test
    find_path_test
    index_graph_test
    test_acyclique_test
    test_connectivity_test
    test_path_test
    ah_mapping_test
    lfit_test
    aleph_exceptions_test
    dyn_treap_test
    geom_algorithms_test
    generate_df_tree_test
    index_graph_intensive_test
    driven_table_test
    uid_test
    fenwick_tree
    tpl_segment_tree_test
    tpl_cartesian_tree_test
    lca_test
    tpl_mo_algorithm_test
    tpl_mo_on_trees_test
    ah_concepts_test
    robust_predicates_test
    blossom_test
    weighted_blossom_test
    min_cost_matching_test
    dominators_test
    interval_tree_test
    test_zero_one_bfs
    test_dial
    test_bidirectional_bfs
    test_ida_star
    link_cut_tree_test
    flat_set_test
    flat_map_test
    small_vector_test
    ring_buffer_test
    tpl_ca_concepts_test
    tpl_ca_storage_test
    tpl_ca_lattice_test
    tpl_ca_neighborhood_test
    tpl_ca_rule_test
    ca_engine_sync_test
    ca_update_scheme_test
    ca_properties_test
    ca_multi_field_test
    ca_checkpoint_test
    tpl_ca_ghost_lattice_test
    tpl_ca_parallel_engine_test
    tpl_ca_hex_lattice_test
    tpl_ca_triangular_lattice_test
    tpl_ca_graph_automaton_test
    ca_metrics_test
    ca_observer_test
    ca_rng_test
    tpl_ca_stochastic_rules_test
    ca_kernels_test
    tpl_ca_continuous_rules_test
    tpl_ca_hashlife_test
    ca_io_test
    ca_io_expected_test
    ca_tikz_frame_stream_test
    ca_visual_sinks_test
    ca_animation_sinks_test
)

# k2tree_test uses gmpfrxx which has ABI incompatibility with libc++
# (system GMP is compiled with libstdc++). Only include for GCC.
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    list(APPEND TEST_PROGRAMS k2tree_test)
endif()

# Tests that need POSIX-only facilities (fork()/signals, BSD sockets,
# pthread wrappers, sys/time) and therefore do not even compile on
# Windows. They are removed from TEST_PROGRAMS and skipped by the
# auto-registration glob below until each one is ported.
set(ALEPH_POSIX_ONLY_TESTS
    ah_date_test
    ah_signal_test
    ca_checkpoint_safety_test
    concurrency_utils_test
    file_b_tree_test
    file_bplus_tree_test
    net_utils_test
    ringfilecache
    timeoutQueue_test
    # tpl_skipList.H uses GCC zero-sized trailing arrays (forward[0]) as base
    # class, which MSVC rejects with C2503.
    skiplist_test
    # ntt.H requires __uint128_t which is a GCC/Clang extension; MSVC has no
    # 128-bit integer type so ntt.H emits #error on that compiler.
    ntt_test
    # The moved-from cases of the numeric classes include ntt.H, for its plans,
    # and the geometry of gmpxx, for RangeTree2D and AABBTree: see ntt_test,
    # montgomery_test and the geometry tests.
    moved_from_numeric_test
    # Montgomery reduction uses __uint128_t % n in mont_reduce (fallback path
    # for large primes).  clang-cl defines __SIZEOF_INT128__ but lacks the
    # __umodti3 runtime support (no compiler-rt on Windows).
    montgomery_test
    # All geometry tests below depend on gmpfrxx.C (excluded on Windows) and/or
    # on the gmpxx C++ ABI (MinGW mangling), which is incompatible with both
    # MSVC and clang-cl. Specific issues:
    #   - MpFrC::rnd and mpq_set_mpfr: defined in gmpfrxx.C (not compiled on Win)
    #   - operator<<(ostream&, mpq_srcptr): declared __declspec(dllimport) in
    #     gmpxx.h with MinGW mangling, unresolvable by link.exe / lld-link
    polygon_test
    line_test
    point_test
    segment_test
    quadtree_test
    eepicgeom_test
    euclidian_graph_test
    robust_predicates_test
    tikzgeom_test
    tikzgeom_algorithms_test
    # gmpfrxx_test exercises gmpfrxx.h directly (MpFrC::rnd from gmpfrxx.C).
    gmpfrxx_test
    # geom_algorithms_test is a combined executable that links ALL sub-test .cc
    # files into one binary. A second GLOB loop also builds each sub-test .cc as
    # a standalone target. All of them call mpfr_class functions (square_root,
    # euclidean_distance, hypot, …) via geom_algorithms.H → polygon.H → point.H
    # → gmpfrxx.h, requiring MpFrC::rnd / mpq_set_mpfr from gmpfrxx.C which is
    # excluded on Windows.
    geom_algorithms_test
    geom_algorithms_test_mec
    geom_algorithms_test_decomp_rangetree_visibility_shortestpath_arrangement
    geom_algorithms_test_edgecases_sweepline_minkowski_kdtree
    geom_algorithms_test_simplification
    geom_algorithms_test_offset
    geom_algorithms_test_boolean_3d_serializer_aabb_misc
    geom_algorithms_test_triangulation_hulls_delaunay
    geom_algorithms_test_cdt
    geom_algorithms_test_trapezoidal_map
)
if(WIN32)
    list(REMOVE_ITEM TEST_PROGRAMS ${ALEPH_POSIX_ONLY_TESTS})
endif()

# gmpfrxx_test streams GMP values, which calls the compiled operator<< of
# libgmpxx. Outside macOS the system libgmpxx is built with libstdc++, so it
# does not link with libc++ (macOS's Homebrew GMP is built with libc++).
set(_ALEPH_GMPXX_LIBCXX_MISMATCH OFF)
string(TOUPPER "${CMAKE_BUILD_TYPE}" _ALEPH_BUILD_TYPE_UPPER)
set(_ALEPH_ACTIVE_CXX_FLAGS
    "${CMAKE_CXX_FLAGS} ${CMAKE_CXX_FLAGS_${_ALEPH_BUILD_TYPE_UPPER}}")
if(NOT APPLE AND CMAKE_CXX_COMPILER_ID MATCHES "Clang"
   AND (ALEPH_USE_LIBCXX OR _ALEPH_ACTIVE_CXX_FLAGS MATCHES "-stdlib=libc\\+\\+"))
    set(_ALEPH_GMPXX_LIBCXX_MISMATCH ON)
    list(REMOVE_ITEM TEST_PROGRAMS gmpfrxx_test)
endif()

# With GCC and Clang, these tests are built under the rules of strict
# aliasing, and at -O2, in every build type. The options of a source file go
# after those of the build type and of its target, so they hold even if the
# flags of the build turn those rules off.
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang" AND NOT MSVC)
    set_source_files_properties(
        strict_aliasing_test.cc strict_aliasing_nodes_test.cc
        strict_aliasing_heap_test.cc strict_aliasing_cookie_test.cc PROPERTIES
        COMPILE_OPTIONS "-O2;-fstrict-aliasing")
endif()

# Create executable for each test program
set(_ALEPH_TEST_EXECUTABLE_TARGETS "")
foreach(test_program ${TEST_PROGRAMS})
    # Check if source file exists
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${test_program}.cc")
        # Avoid collisions with targets created elsewhere in the project (e.g. Examples/).
        set(test_exe ${test_program})
        if(TARGET ${test_exe})
            set(test_exe tests_${test_exe})
        endif()

        if(test_program STREQUAL "geom_algorithms_test")
            add_executable(${test_exe}
                ${test_program}.cc
                geom_algorithms_test_triangulation_hulls_delaunay.cc
                geom_algorithms_test_edgecases_sweepline_minkowski_kdtree.cc
                geom_algorithms_test_decomp_rangetree_visibility_shortestpath_arrangement.cc
                geom_algorithms_test_boolean_3d_serializer_aabb_misc.cc
                geom_algorithms_test_cdt.cc
                geom_algorithms_test_mec.cc
                geom_algorithms_test_simplification.cc
                geom_algorithms_test_offset.cc
                geom_algorithms_test_trapezoidal_map.cc
            )
        else()
            add_executable(${test_exe} ${test_program}.cc)
        endif()
        list(APPEND _ALEPH_TEST_EXECUTABLE_TARGETS ${test_exe})

        # Link with Aleph library and system libraries
        target_link_libraries(${test_exe} PRIVATE
            Aleph
            GTest::gtest_main
            GTest::gtest
            ${ALEPH_SYSTEM_LIBS}
        )

        # Tests intentionally discard some [[nodiscard]] results (e.g., when only
        # verifying side-effects or exception behavior). Keep this warning for
        # library/users, but silence it for test targets.
        if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
            target_compile_options(${test_exe} PRIVATE -Wno-unused-result)
        endif()

        # Without the elisions that the language does not require, so that
        # the tests of the moves of the lists see a move that a compiler may
        # not elide, as that of a named result
        if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang" AND test_program MATCHES "^(dyndlist|htlist|dynliststack|dynlistqueue)$")
            target_compile_options(${test_exe} PRIVATE -fno-elide-constructors)
        endif()

        # Add test to CTest (gtest_discover_tests for IDE integration). The
        # tests of the thread pool measure its speedup: they run alone, so
        # that the tests that ctest runs at the same time leave them the cores
        if(test_program STREQUAL "thread_pool_test")
            gtest_discover_tests(${test_exe} DISCOVERY_MODE PRE_TEST PROPERTIES RUN_SERIAL TRUE)
        else()
            gtest_discover_tests(${test_exe} DISCOVERY_MODE PRE_TEST)
        endif()

        # Optional: Install test executable
        # install(TARGETS ${test_program} DESTINATION bin/tests)
    else()
        message(WARNING "Source file not found for test: ${test_program}.cc")
    endif()
endforeach()

# -----------------------------------------------------------------------------
# Auto-register any remaining test sources in this directory.
#
# Goal: if a new *.cc file is added under Tests/, it should automatically become
# a runnable target (and a CTest entry) so IDEs can discover it without having
# to update the lists above.
#
# We keep the explicit lists above as authoritative (they allow custom linking
# decisions). This block only creates targets for sources that were not already
# handled.
# -----------------------------------------------------------------------------

set(_ALEPH_KNOWN_TEST_TARGETS "${TEST_PROGRAMS}")
list(APPEND _ALEPH_KNOWN_TEST_TARGETS regular_polygon_msan_probe)

# Not a program: the second translation unit of ah_convert_composition_test.
list(APPEND _ALEPH_KNOWN_TEST_TARGETS ah_convert_composition_other)

# xml_graph.H needs libxml++ 2.6, located through pkg-config. Hosts without it
# (e.g. CI) do not build xml_graph_test; it is always kept out of the glob below.
list(APPEND _ALEPH_KNOWN_TEST_TARGETS xml_graph_test)
find_package(PkgConfig QUIET)
if(PKG_CONFIG_FOUND)
    pkg_check_modules(ALEPH_LIBXMLXX QUIET IMPORTED_TARGET libxml++-2.6)
endif()
# The libxml++ of a distribution is built with its C++ library, and its
# headers use std::auto_ptr: with libc++ it neither compiles nor links. The test
# is built only if a program that uses it builds with the flags of this build.
if(TARGET PkgConfig::ALEPH_LIBXMLXX)
    include(CheckCXXSourceCompiles)
    set(CMAKE_REQUIRED_LIBRARIES PkgConfig::ALEPH_LIBXMLXX)
    # ALEPH_USE_LIBCXX passes -stdlib=libc++ as an option of the directory,
    # which the check does not inherit
    if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND ALEPH_USE_LIBCXX)
        set(CMAKE_REQUIRED_FLAGS -stdlib=libc++)
        set(CMAKE_REQUIRED_LINK_OPTIONS -stdlib=libc++)
    endif()
    # Checked at each configure: the library or the flags may have changed
    unset(ALEPH_LIBXMLXX_USABLE CACHE)
    check_cxx_source_compiles("
#include <libxml++/libxml++.h>
int main() { xmlpp::Document doc; doc.create_root_node(\"aleph\"); return 0; }"
        ALEPH_LIBXMLXX_USABLE)
    unset(CMAKE_REQUIRED_LIBRARIES)
    unset(CMAKE_REQUIRED_FLAGS)
    unset(CMAKE_REQUIRED_LINK_OPTIONS)
endif()
if(TARGET PkgConfig::ALEPH_LIBXMLXX AND ALEPH_LIBXMLXX_USABLE)
    add_executable(xml_graph_test xml_graph_test.cc)
    list(APPEND _ALEPH_TEST_EXECUTABLE_TARGETS xml_graph_test)
    target_link_libraries(xml_graph_test PRIVATE
        Aleph
        GTest::gtest_main
        GTest::gtest
        ${ALEPH_SYSTEM_LIBS}
        PkgConfig::ALEPH_LIBXMLXX
    )
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(xml_graph_test PRIVATE -Wno-unused-result)
    endif()
    gtest_discover_tests(xml_graph_test DISCOVERY_MODE PRE_TEST)
    message(STATUS "libxml++-2.6 found: building xml_graph_test")
elseif(TARGET PkgConfig::ALEPH_LIBXMLXX)
    message(STATUS "libxml++-2.6 found, but it does not build with this compiler "
                   "and C++ library: xml_graph_test is not built")
else()
    message(STATUS "libxml++-2.6 not found: xml_graph_test is not built")
endif()

# The exhaustive tests of the graph algorithms and their contract matrix,
# graph_exhaustive_*_test.cc and graph_contract_matrix_*_test.cc, take long
# to compile: in a CI (the environment variable CI), only the jobs that ask
# for them with ALEPH_GRAPH_HARNESS_TESTS=ON build them
if(DEFINED ENV{CI})
    set(ALEPH_GRAPH_HARNESS_TESTS_DEFAULT OFF)
else()
    set(ALEPH_GRAPH_HARNESS_TESTS_DEFAULT ON)
endif()
option(ALEPH_GRAPH_HARNESS_TESTS
       "Build the exhaustive tests of the graph algorithms and their contract matrix"
       ${ALEPH_GRAPH_HARNESS_TESTS_DEFAULT})

file(GLOB _ALEPH_ALL_TEST_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cc")
foreach(_src ${_ALEPH_ALL_TEST_SOURCES})
    get_filename_component(_name "${_src}" NAME_WE)

    if(NOT ALEPH_GRAPH_HARNESS_TESTS AND
       _name MATCHES "^graph_(exhaustive|contract_matrix)_")
        continue()
    endif()

    # Skip k2tree_test with clang (GMP/libc++ incompatibility)
    if(_name STREQUAL "k2tree_test" AND NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        continue()
    endif()

    # Skip gmpfrxx_test with libc++ outside macOS (see above).
    if(_name STREQUAL "gmpfrxx_test" AND _ALEPH_GMPXX_LIBCXX_MISMATCH)
        continue()
    endif()

    # Skip POSIX-only tests on Windows (see ALEPH_POSIX_ONLY_TESTS above).
    if(WIN32 AND _name IN_LIST ALEPH_POSIX_ONLY_TESTS)
        continue()
    endif()

    # Skip files already registered by the lists above.
    list(FIND _ALEPH_KNOWN_TEST_TARGETS "${_name}" _known_idx)
    if(NOT _known_idx EQUAL -1)
        continue()
    endif()

    # Avoid collisions with targets created elsewhere in the project.
    set(_auto_target "${_name}")
    if(TARGET ${_auto_target})
        set(_auto_target "tests_${_auto_target}")
    endif()

    if(NOT TARGET ${_auto_target})
        add_executable(${_auto_target} "${_src}")
        list(APPEND _ALEPH_TEST_EXECUTABLE_TARGETS ${_auto_target})

        # Default linking: prefer the full Aleph link set so most tests "just work".
        # This is intentionally conservative (more deps) to maximize executability.
        target_link_libraries(${_auto_target} PRIVATE
            Aleph
            GTest::gtest_main
            GTest::gtest
            ${ALEPH_SYSTEM_LIBS}
        )

        if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
            target_compile_options(${_auto_target} PRIVATE -Wno-unused-result)
        endif()

        gtest_discover_tests(${_auto_target} DISCOVERY_MODE PRE_TEST)
    endif()
endforeach()

if(TARGET planarity_test)
    get_filename_component(_ALEPH_TEST_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
    target_compile_definitions(planarity_test PRIVATE
        ALEPH_TEST_SOURCE_DIR="${_ALEPH_TEST_SOURCE_DIR}")
endif()

# experimental_async.H offers its API only if ALEPH_ENABLE_EXPERIMENTAL_ASYNC
# is 1, which no build sets: experimental_async_test checks that it is off,
# and experimental_async_on_test runs the tests of the API, under a prefix of
# their own
if(TARGET experimental_async_test)
    add_executable(experimental_async_on_test experimental_async_test.cc)
    list(APPEND _ALEPH_TEST_EXECUTABLE_TARGETS experimental_async_on_test)
    target_link_libraries(experimental_async_on_test PRIVATE
        Aleph
        GTest::gtest_main
        GTest::gtest
        ${ALEPH_SYSTEM_LIBS}
    )
    target_compile_definitions(experimental_async_on_test PRIVATE
        ALEPH_ENABLE_EXPERIMENTAL_ASYNC=1)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(experimental_async_on_test PRIVATE -Wno-unused-result)
    endif()
    gtest_discover_tests(experimental_async_on_test
        TEST_PREFIX "async_on." DISCOVERY_MODE PRE_TEST)
endif()

# ah-convert.H and ah-stl-utils.H, included in opposite orders by two
# translation units of the same program.
if(TARGET ah_convert_composition_test)
    target_sources(ah_convert_composition_test PRIVATE ah_convert_composition_other.cc)
endif()

# cxx_standard_test checks that the tests are compiled with the standard that
# the build selected, which the library target records.
if(TARGET cxx_standard_test)
    get_target_property(_ALEPH_LIBRARY_CXX_STANDARD Aleph CXX_STANDARD)
    target_compile_definitions(cxx_standard_test PRIVATE
        ALEPH_EXPECTED_CXX_STANDARD=${_ALEPH_LIBRARY_CXX_STANDARD})
endif()

# The keys of gigabytes of hash_key_length_test need a build without
# sanitizers. Before GCC 14, which answers __has_feature, GCC gives no sign
# of UndefinedBehaviorSanitizer alone, so the build tells the test of any
# -fsanitize in the flags of the configuration that it compiles: with a
# generator of several configurations, such as Ninja Multi-Config,
# CMAKE_BUILD_TYPE is empty and each configuration has its own flags.
if(TARGET hash_key_length_test)
    if(ALEPH_USE_SANITIZERS OR ALEPH_USE_MEMORY_SANITIZER
       OR CMAKE_CXX_FLAGS MATCHES "-fsanitize")
        target_compile_definitions(hash_key_length_test PRIVATE HASH_TEST_SANITIZED=1)
    endif()
    get_property(_ALEPH_MULTI_CONFIG GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
    if(_ALEPH_MULTI_CONFIG)
        set(_ALEPH_HASH_TEST_CONFIGS ${CMAKE_CONFIGURATION_TYPES})
    else()
        set(_ALEPH_HASH_TEST_CONFIGS ${CMAKE_BUILD_TYPE})
    endif()
    foreach(_ALEPH_HASH_TEST_CONFIG IN LISTS _ALEPH_HASH_TEST_CONFIGS)
        string(TOUPPER "${_ALEPH_HASH_TEST_CONFIG}" _ALEPH_HASH_TEST_CONFIG_UPPER)
        if("${CMAKE_CXX_FLAGS_${_ALEPH_HASH_TEST_CONFIG_UPPER}}" MATCHES "-fsanitize")
            target_compile_definitions(hash_key_length_test PRIVATE
                "$<$<CONFIG:${_ALEPH_HASH_TEST_CONFIG}>:HASH_TEST_SANITIZED=1>")
        endif()
    endforeach()
endif()

# Enable generated-document smoke tests only when the complete local TikZ
# toolchain used by them is available. The GoogleTest case remains present and
# reports itself as skipped on hosts without these optional LaTeX components.
find_program(ALEPH_PDFLATEX_EXECUTABLE pdflatex)
find_program(ALEPH_KPSEWHICH_EXECUTABLE kpsewhich)
set(ALEPH_HAVE_TIKZ_LATEX_TOOLCHAIN OFF)
if(ALEPH_PDFLATEX_EXECUTABLE AND ALEPH_KPSEWHICH_EXECUTABLE)
    set(ALEPH_HAVE_TIKZ_LATEX_TOOLCHAIN ON)
    foreach(_latex_resource standalone.cls beamer.cls tikz.sty)
        execute_process(
            COMMAND ${ALEPH_KPSEWHICH_EXECUTABLE} ${_latex_resource}
            RESULT_VARIABLE _latex_resource_status
            OUTPUT_VARIABLE _latex_resource_path
            OUTPUT_STRIP_TRAILING_WHITESPACE
        )
        if(NOT _latex_resource_status EQUAL 0 OR _latex_resource_path STREQUAL "")
            set(ALEPH_HAVE_TIKZ_LATEX_TOOLCHAIN OFF)
        endif()
    endforeach()
endif()

if(ALEPH_HAVE_TIKZ_LATEX_TOOLCHAIN AND TARGET tikzgeom_algorithms_test)
    target_compile_definitions(tikzgeom_algorithms_test PRIVATE
        ALEPH_PDFLATEX_EXECUTABLE="${ALEPH_PDFLATEX_EXECUTABLE}"
    )
endif()

add_custom_target(aleph_build_tests DEPENDS ${_ALEPH_TEST_EXECUTABLE_TARGETS})
add_custom_target(aleph_check
    COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure
    DEPENDS aleph_build_tests
)

find_program(ALEPH_RUBY_EXECUTABLE ruby)
find_package(Python3 COMPONENTS Interpreter QUIET)

if(TARGET polynomial_benchmark)
    add_dependencies(aleph_build_tests polynomial_benchmark)
    add_test(
        NAME PolynomialRelease.BenchmarkValidate
        COMMAND polynomial_benchmark --validate
    )
endif()

if(ALEPH_RUBY_EXECUTABLE AND Python3_EXECUTABLE AND TARGET polynomial_reference_probe)
    add_dependencies(aleph_build_tests polynomial_reference_probe)
    add_test(
        NAME PolynomialRelease.ReferenceCrossCheck
        COMMAND ${ALEPH_RUBY_EXECUTABLE}
                ${CMAKE_CURRENT_SOURCE_DIR}/../scripts/polynomial_reference_check.rb
                --probe
                $<TARGET_FILE:polynomial_reference_probe>
                --python
                ${Python3_EXECUTABLE}
    )
endif()

if(TARGET fft_benchmark)
    add_dependencies(aleph_build_tests fft_benchmark)
    add_test(
        NAME FFTRelease.BenchmarkValidate
        COMMAND fft_benchmark --validate
    )
endif()

if(ALEPH_RUBY_EXECUTABLE AND TARGET fft_reference_probe)
    add_dependencies(aleph_build_tests fft_reference_probe)
    add_test(
        NAME FFTRelease.ReferenceCrossCheck
        COMMAND ${ALEPH_RUBY_EXECUTABLE}
                ${CMAKE_CURRENT_SOURCE_DIR}/../scripts/fft_reference_check.rb
                --probe
                $<TARGET_FILE:fft_reference_probe>
    )
endif()

if(ALEPH_RUBY_EXECUTABLE AND TARGET fft_benchmark AND TARGET fft_reference_probe)
    add_test(
        NAME FFTRelease.Audit
        COMMAND ${ALEPH_RUBY_EXECUTABLE}
                ${CMAKE_CURRENT_SOURCE_DIR}/../scripts/fft_release_audit.rb
                --fft-benchmark
                $<TARGET_FILE:fft_benchmark>
                --fft-reference
                $<TARGET_FILE:fft_reference_probe>
    )
endif()

set(ALEPH_INSTALL_HEADER_CLOSURE_SCRIPT
    ${CMAKE_CURRENT_SOURCE_DIR}/../scripts/install_header_closure_check.rb)

if(ALEPH_RUBY_EXECUTABLE)
    if(NOT EXISTS ${ALEPH_INSTALL_HEADER_CLOSURE_SCRIPT})
        message(FATAL_ERROR
            "Missing required test helper script: "
            "${ALEPH_INSTALL_HEADER_CLOSURE_SCRIPT}"
        )
    endif()

    add_test(
        NAME CompilerSdk.InstallHeaderClosure
        COMMAND ${ALEPH_RUBY_EXECUTABLE}
                ${ALEPH_INSTALL_HEADER_CLOSURE_SCRIPT}
                --repo
                ${CMAKE_CURRENT_SOURCE_DIR}/..
    )
endif()

add_test(
    NAME CompilerSdk.InstallHeadersSmoke
    COMMAND ${CMAKE_COMMAND}
            -DBUILD_DIR=${CMAKE_BINARY_DIR}
            -DCXX_COMPILER=${CMAKE_CXX_COMPILER}
            -DSMOKE_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/compiler_sdk_install_smoke.cc
            -P ${CMAKE_CURRENT_SOURCE_DIR}/compiler_sdk_install_smoke.cmake
)

# The tests that follow compile code to check what the compiler says of it,
# which takes minutes and does not depend on the options of the build: in
# a CI (the environment variable CI), they run only in the jobs that ask for
# them with ALEPH_COMPILE_CHECKS=ON
if(DEFINED ENV{CI})
    set(ALEPH_COMPILE_CHECKS_DEFAULT OFF)
else()
    set(ALEPH_COMPILE_CHECKS_DEFAULT ON)
endif()
option(ALEPH_COMPILE_CHECKS
       "Run the tests that compile code to check its diagnostics"
       ${ALEPH_COMPILE_CHECKS_DEFAULT})

# An else right after a conditional macro of ah-errors.H, parse_utils.H or
# ah-trace.H, with no if around it, must not compile (ah_errors_else_test.cc
# checks the else after one with an if around it). The script calls the
# compiler with the options of GCC, which clang-cl does not take.
if(ALEPH_COMPILE_CHECKS AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang" AND
   NOT CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
    add_test(
        NAME AhErrors.ElseRightAfterAMacroDoesNotCompile
        COMMAND ${CMAKE_COMMAND}
                -DCXX_COMPILER=${CMAKE_CXX_COMPILER}
                -DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/..
                -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/ah_errors_else_check
                -P ${CMAKE_CURRENT_SOURCE_DIR}/ah_errors_else_check.cmake
    )

    # What follows a macro that throws for a constant condition is
    # unreachable, and the compiler sees it: compiled with -Werror
    add_test(
        NAME AhErrors.WhatFollowsAThrowIsUnreachable
        COMMAND ${CMAKE_COMMAND}
                -DCXX_COMPILER=${CMAKE_CXX_COMPILER}
                -DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/..
                -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/ah_errors_reachability_check
                -P ${CMAKE_CURRENT_SOURCE_DIR}/ah_errors_reachability_check.cmake
    )

    # The conditional macros take, as their condition, what an if takes but
    # a declaration
    add_test(
        NAME AhErrors.TheConditionIsThatOfAnIf
        COMMAND ${CMAKE_COMMAND}
                -DCXX_COMPILER=${CMAKE_CXX_COMPILER}
                -DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/..
                -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/ah_errors_condition_check
                -P ${CMAKE_CURRENT_SOURCE_DIR}/ah_errors_condition_check.cmake
    )

    # A floating flow of tpl_net.H needs strict floating arithmetic: with
    # -ffast-math it must not compile
    add_test(
        NAME NetFlows.FloatingFlowsNeedStrictArithmetic
        COMMAND ${CMAKE_COMMAND}
                -DCXX_COMPILER=${CMAKE_CXX_COMPILER}
                -DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/..
                -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/net_fast_math_check
                -P ${CMAKE_CURRENT_SOURCE_DIR}/net_fast_math_check.cmake
    )

    # What the contract matrix of the graph templates cannot hold: the
    # combinations that do not compile yet, which must still fail, those
    # that must never compile, and their controls
    add_test(
        NAME GraphContracts.CombinationsThatDoNotCompile
        COMMAND ${CMAKE_COMMAND}
                -DCXX_COMPILER=${CMAKE_CXX_COMPILER}
                -DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/..
                -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/graph_contract_compile_check
                -P ${CMAKE_CURRENT_SOURCE_DIR}/graph_contract_compile_check.cmake
    )

    # aleph-exceptions.H, deprecated, warns where a program uses it, and
    # not where it uses LFit, which throws SizeMismatch until 8.0.0
    add_test(
        NAME AlephExceptions.DeprecationWarnsOnlyWhereTheyAreUsed
        COMMAND ${CMAKE_COMMAND}
                -DCXX_COMPILER=${CMAKE_CXX_COMPILER}
                -DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/..
                -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/aleph_exceptions_deprecation_check
                -P ${CMAKE_CURRENT_SOURCE_DIR}/aleph_exceptions_deprecation_check.cmake
    )
endif()

# Phase 25 — C ABI smoke test: a pure-C (C99) consumer that links the flat
# C ABI shared library and drives a Game of Life through it.
if(ALEPH_BUILD_C_API AND TARGET alephca_c)
    add_executable(c_abi_smoke c_abi_smoke.c)
    # The source is compiled as C99 (proving the header is C-consumable), but
    # the link uses the C++ driver: libalephca_c is a C++ library, so the C++
    # runtime must be on the link line. This matters under sanitizers, where
    # the C driver alone cannot resolve the C++ UBSan vptr runtime
    # (__ubsan_vptr_type_cache, __ubsan_handle_dynamic_type_cache_miss_abort).
    set_target_properties(c_abi_smoke PROPERTIES
        C_STANDARD 99
        C_STANDARD_REQUIRED ON
        LINKER_LANGUAGE CXX)
    target_link_libraries(c_abi_smoke PRIVATE alephca_c)
    # Windows has no rpath: the loader will not find alephca_c.dll next to the
    # test unless we put it there (otherwise CTest reports 0xc0000135,
    # STATUS_DLL_NOT_FOUND). On Linux/macOS the build rpath already resolves it.
    if(WIN32)
        add_custom_command(TARGET c_abi_smoke POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:alephca_c> $<TARGET_FILE_DIR:c_abi_smoke>
            VERBATIM)
    endif()
    add_test(NAME c_abi_smoke COMMAND c_abi_smoke)
endif()

message(STATUS "Configured ${CMAKE_PROJECT_NAME} with Google Test")
message(STATUS "  Standard test programs: ${TEST_PROGRAMS}")
message(STATUS "  Use 'make test' or 'ctest' to run all tests")
message(STATUS "  Use 'ctest -R _test' to run only exhaustive tests")
