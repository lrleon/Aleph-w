# Examples share configuration from the parent project; only add targets here

set(EXAMPLES_WARN_FLAGS "-Wall -Wextra -Wcast-align -Wno-sign-compare -Wno-write-strings -Wno-parentheses")
set(EXAMPLES_COMMON_FLAGS "-DMESSAGES -D_GLIBCXX__PTHREADS -D_REENTRANT -D__extern_always_inline=\"extern __always_inline\"")

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${EXAMPLES_WARN_FLAGS} ${EXAMPLES_COMMON_FLAGS}")
set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -DDEBUG -O0 -g3")

include_directories(${CMAKE_CURRENT_SOURCE_DIR}/..)
include_directories(${CMAKE_CURRENT_SOURCE_DIR})

# Use glob-based discovery for EXAMPLE_SOURCES instead of a hardcoded list
# to improve maintainability. The CONFIGURE_DEPENDS flag enables automatic
# re-configuration of the build system when new files are added or removed
# from the directory. Note that while this simplifies adding new examples,
# it may have minor performance impacts on some build systems and behavior
# can be platform-dependent.
file(GLOB EXAMPLE_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/*.C"
    "${CMAKE_CURRENT_SOURCE_DIR}/*.CC"
    "${CMAKE_CURRENT_SOURCE_DIR}/*.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/*.c"
)

# Exclude known non-standalone or helper files that should not be built 
# as individual executables.
set(EXCLUDED_EXAMPLES
    "${CMAKE_CURRENT_SOURCE_DIR}/fft_benchmark.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/fft_reference_probe.cc"
)

foreach(excluded_file IN LISTS EXCLUDED_EXAMPLES)
    list(REMOVE_ITEM EXAMPLE_SOURCES "${excluded_file}")
endforeach()

foreach(source_file IN LISTS EXAMPLE_SOURCES)
    get_filename_component(program "${source_file}" NAME_WE)

    add_executable(${program} "${source_file}")
    target_link_libraries(${program} PRIVATE Aleph ${ALEPH_SYSTEM_LIBS})

    get_filename_component(_ext "${source_file}" EXT)
    if(_ext STREQUAL ".c")
        set_source_files_properties("${source_file}" PROPERTIES LANGUAGE CXX)
    endif()
endforeach()

if(BUILD_TESTS)
    if(TARGET adaptive_huffman_example)
        add_test(NAME AdaptiveHuffmanExample.RoundTrip
                 COMMAND $<TARGET_FILE:adaptive_huffman_example>)
    endif()
    if(TARGET adaptive_huffman_visual_example)
        add_test(NAME AdaptiveHuffmanExample.VisualGallery
                 COMMAND $<TARGET_FILE:adaptive_huffman_visual_example>
                         ${CMAKE_CURRENT_BINARY_DIR}/adaptive_huffman_gallery.html)
        # These two read the page that the example writes: the empty message
        # must give its initial frame alone, and markup characters must stay text
        set(_VERIFY_ADAPTIVE_HUFFMAN_GALLERY
            ${CMAKE_CURRENT_SOURCE_DIR}/verify_adaptive_huffman_gallery.cmake)
        add_test(NAME AdaptiveHuffmanExample.EmptyGallery
                 COMMAND ${CMAKE_COMMAND}
                         -DEXAMPLE_PATH=$<TARGET_FILE:adaptive_huffman_visual_example>
                         -DOUTPUT_PATH=${CMAKE_CURRENT_BINARY_DIR}/adaptive_huffman_empty.html
                         -DMODE=empty
                         -P ${_VERIFY_ADAPTIVE_HUFFMAN_GALLERY})
        add_test(NAME AdaptiveHuffmanExample.EscapedGallery
                 COMMAND ${CMAKE_COMMAND}
                         -DEXAMPLE_PATH=$<TARGET_FILE:adaptive_huffman_visual_example>
                         -DOUTPUT_PATH=${CMAKE_CURRENT_BINARY_DIR}/adaptive_huffman_escaped.html
                         -DMODE=escaped
                         -P ${_VERIFY_ADAPTIVE_HUFFMAN_GALLERY})
    endif()

    # The example checks what it prints: its exit status says whether the
    # matrix kept what was written and sorted its rows
    if(TARGET packed_matrix_example)
        add_test(NAME PackedMatrixExample.Run
                 COMMAND $<TARGET_FILE:packed_matrix_example>)
    endif()

    # The files of avl_to_btreepic() name each node with its address
    if(TARGET btreepic)
        add_test(NAME BtreepicExample.WideNodeNumbers
                 COMMAND ${CMAKE_COMMAND}
                         -DEXAMPLE_PATH=$<TARGET_FILE:btreepic>
                         -DOUTPUT_PREFIX=${CMAKE_CURRENT_BINARY_DIR}/btreepic_nodes
                         -P ${CMAKE_CURRENT_SOURCE_DIR}/verify_btreepic.cmake)
    endif()

    set(_VERIFY_REFERENCE_EXAMPLE
        ${CMAKE_CURRENT_SOURCE_DIR}/verify_reference_example.cmake)

    # Compile the maintained TikZ documents when their optional LaTeX
    # toolchain is complete. These tests execute the real examples so API and
    # layout regressions in their inputs cannot be hidden by synthetic scenes.
    find_program(ALEPH_EXAMPLES_PDFLATEX_EXECUTABLE pdflatex)
    find_program(ALEPH_EXAMPLES_KPSEWHICH_EXECUTABLE kpsewhich)
    set(ALEPH_EXAMPLES_HAVE_TIKZ_LATEX_TOOLCHAIN OFF)
    if(ALEPH_EXAMPLES_PDFLATEX_EXECUTABLE AND
       ALEPH_EXAMPLES_KPSEWHICH_EXECUTABLE)
        set(ALEPH_EXAMPLES_HAVE_TIKZ_LATEX_TOOLCHAIN ON)
        foreach(_latex_resource standalone.cls beamer.cls tikz.sty)
            execute_process(
                COMMAND ${ALEPH_EXAMPLES_KPSEWHICH_EXECUTABLE}
                        ${_latex_resource}
                RESULT_VARIABLE _latex_resource_status
                OUTPUT_VARIABLE _latex_resource_path
                OUTPUT_STRIP_TRAILING_WHITESPACE
            )
            if(NOT _latex_resource_status EQUAL 0 OR
               _latex_resource_path STREQUAL "")
                set(ALEPH_EXAMPLES_HAVE_TIKZ_LATEX_TOOLCHAIN OFF)
            endif()
        endforeach()
    endif()

    if(ALEPH_EXAMPLES_HAVE_TIKZ_LATEX_TOOLCHAIN)
        set(_VERIFY_LATEX_EXAMPLE
            ${CMAKE_CURRENT_SOURCE_DIR}/verify_latex_example.cmake)

        function(add_tikz_latex_example_test test_name target mode)
            if(NOT TARGET ${target})
                return()
            endif()

            set(_output_dir
                ${CMAKE_CURRENT_BINARY_DIR}/latex-smoke/${test_name})
            add_test(
                NAME ${test_name}
                COMMAND ${CMAKE_COMMAND}
                        -DEXAMPLE_PATH=$<TARGET_FILE:${target}>
                        -DPDFLATEX_PATH=${ALEPH_EXAMPLES_PDFLATEX_EXECUTABLE}
                        -DOUTPUT_DIR=${_output_dir}
                        -DMODE=${mode}
                        -P ${_VERIFY_LATEX_EXAMPLE}
            )
        endfunction()

        add_tikz_latex_example_test(
            TikzExamples.RenderFeaturesStandalone
            tikz_render_features_example standalone)
        add_tikz_latex_example_test(
            TikzExamples.SceneOverlaysBeamer
            tikz_scene_overlays_example beamer)
        add_tikz_latex_example_test(
            TikzExamples.SceneOverlaysHandout
            tikz_scene_overlays_example handout)
    endif()

    if(TARGET backtracking_nqueens_example)
        add_test(
            NAME StateSearchExamples.NQueens
            COMMAND ${CMAKE_COMMAND}
                    -DEXAMPLE_PATH=$<TARGET_FILE:backtracking_nqueens_example>
                    "-DEXPECT_SUBSTRINGS=N-Queens reference example\;Solutions found: 2\;First solution signature: 1302"
                    -P ${_VERIFY_REFERENCE_EXAMPLE}
        )
    endif()

    if(TARGET branch_and_bound_knapsack_example)
        add_test(
            NAME StateSearchExamples.Knapsack
            COMMAND ${CMAKE_COMMAND}
                    -DEXAMPLE_PATH=$<TARGET_FILE:branch_and_bound_knapsack_example>
                    "-DEXPECT_SUBSTRINGS=0/1 Knapsack reference example\;Optimal value: 90\;Chosen items: 0 2"
                    -P ${_VERIFY_REFERENCE_EXAMPLE}
        )
    endif()

    if(TARGET negamax_tictactoe_example)
        add_test(
            NAME StateSearchExamples.TicTacToe
            COMMAND ${CMAKE_COMMAND}
                    -DEXAMPLE_PATH=$<TARGET_FILE:negamax_tictactoe_example>
                    "-DEXPECT_SUBSTRINGS=Tic-Tac-Toe reference example\;Negamax best move: 4\;Alpha-Beta best move: 4"
                    -P ${_VERIFY_REFERENCE_EXAMPLE}
        )
    endif()

    if(TARGET crypto_arbitrage_example)
        add_test(
            NAME GraphExamples.CryptoArbitrage
            COMMAND ${CMAKE_COMMAND}
                    -DEXAMPLE_PATH=$<TARGET_FILE:crypto_arbitrage_example>
                    "-DEXPECT_SUBSTRINGS=Crypto arbitrage reference example\;Market: 6 assets, 10 pairs\;BTC -> USDT -> ETH -> BTC  (3 trades, gain +0.697%)\;ADA -> BNB -> USDT -> ADA  (3 trades, gain +0.498%)\;Opportunities found: 2\;Opportunities found: 1\;at most 2 trades: no profitable cycle\;of the best in log terms, a rigorous bound\;Karp minimum mean cycle"
                    -P ${_VERIFY_REFERENCE_EXAMPLE}
        )
    endif()

    if(TARGET state_search_benchmark)
        add_test(
            NAME StateSearchBenchmark.Validate
            COMMAND $<TARGET_FILE:state_search_benchmark> --validate
        )
    endif()
endif()

list(LENGTH EXAMPLE_SOURCES _total_examples)
message(STATUS "Configured ${CMAKE_PROJECT_NAME} examples (${_total_examples} targets)")
