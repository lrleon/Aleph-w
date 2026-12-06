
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


/**
 * @file map_arena_example.C
 * @brief Example demonstrating MapArena memory-mapped file allocator
 *
 * This example demonstrates `MapArena`, a specialized memory allocator that
 * uses memory-mapped files (`mmap`) as its backing store. This provides
 * efficient memory management for large datasets and enables interesting
 * persistence and sharing capabilities.
 *
 * ## What is an Arena Allocator?
 *
 * An arena allocator (also called a region allocator or bump allocator) is
 * a memory management strategy where:
 * - **Allocation**: Simply increment a pointer (very fast, O(1))
 * - **Deallocation**: Not supported individually (or only en masse)
 * - **Memory**: Allocated from a contiguous region
 * - **Lifetime**: All allocations share the same lifetime
 *
 * **Advantages**:
 * - Extremely fast allocation (just pointer increment)
 * - No fragmentation (contiguous memory)
 * - Simple implementation
 * - Fast deallocation (free entire arena at once)
 *
 * **Disadvantages**:
 * - No individual deallocation
 * - Fixed lifetime (all allocations freed together)
 *
 * ## MapArena: Memory-Mapped Arena
 *
 * ### Key Features
 *
 * - **Memory-mapped**: Uses `mmap()` for backing storage
 * - **File-backed**: Can persist to disk (with limitations)
 * - **Growable**: Automatically remaps when more space needed
 * - **Efficient**: Fast allocation, good for large datasets
 *
 * ### How It Works
 *
 * 1. **Reserve**: Map a file region into memory
 * 2. **Commit**: Mark region as usable
 * 3. **Allocate**: Bump pointer forward (O(1))
 * 4. **Grow**: If full, remap larger file region
 * 5. **Deallocate**: Unmap entire region (or let OS handle it)
 *
 * ## Features Demonstrated
 *
 * ### Basic Operations
 * - **Reserve/Commit**: Set up memory-mapped region
 * - **Allocation**: Allocate memory blocks
 * - **Growth**: Automatic remapping when full
 *
 * ### Advanced Usage
 * - **Iteration**: Iterate over allocated memory blocks
 * - **Structured data**: Store and retrieve structured types
 * - **Move semantics**: Efficient transfer of ownership
 *
 * ## Use Cases
 *
 * ### Large Data Processing
 * - Process datasets larger than RAM
 * - Streaming data processing
 * - Database temporary storage
 *
 * ### Bump Allocator Pattern
 * - Fast temporary allocations
 * - Scratch space for algorithms
 * - Stack-like allocation pattern
 *
 * ### Memory-Efficient Storage
 * - Reduce memory fragmentation
 * - Efficient for many small allocations
 * - Good cache locality (contiguous memory)
 *
 * ### Potential Persistence
 * - **Note**: Current implementation doesn't persist allocation offset
 * - Could be extended for true persistence
 * - Useful for crash recovery scenarios
 *
 * ## Performance Characteristics
 *
 * | Operation | Complexity | Notes |
 * |-----------|-----------|-------|
 * | Allocation | O(1) | Just pointer increment |
 * | Deallocation | O(1) | Free entire arena |
 * | Growth | O(n) | Remap operation |
 * | Iteration | O(n) | Linear scan |
 *
 * **Memory overhead**: Minimal (just pointer tracking)
 *
 * ## Limitations
 *
 * ### Current Implementation
 * - Allocation offset (`end_`) not persisted to disk
 * - For true persistence, store metadata separately
 * - Or extend class to handle persistence
 *
 * ### General Arena Limitations
 * - No individual deallocation
 * - Fixed lifetime for all allocations
 * - Not suitable for long-lived, variable-lifetime data
 *
 * ## When to Use MapArena
 *
 * ✅ **Good for**:
 * - Temporary allocations with same lifetime
 * - Large datasets needing contiguous memory
 * - Fast allocation requirements
 * - Memory-mapped file benefits needed
 *
 * ❌ **Not good for**:
 * - Individual deallocation needed
 * - Variable lifetimes
 * - Small, scattered allocations
 * - Real-time systems (remapping can cause delays)
 *
 * ## Usage Example
 *
 * ```cpp
 * MapArena arena("backing_file.dat", 1024 * 1024); // 1MB initial
 *
 * // Allocate some data
 * int* data = arena.allocate<int>(100); // 100 integers
 *
 * // Use data...
 *
 * // All allocations freed when arena destroyed
 * ```
 *
 * @see ah-map-arena.H MapArena implementation
 * @author Leandro Rabindranath León
 * @ingroup Examples
 */

#include <iostream>
#include <iomanip>
#include <string>
#include <cstring>
#include <filesystem>

#include <ah-map-arena.H>

using namespace std;
using namespace Aleph;
namespace fs = std::filesystem;

// ============================================================================
// Helper functions
// ============================================================================

void print_header(const string& title)
{
  cout << "\n";
  cout << "+" << string(70, '-') << "+" << endl;
  cout << "| " << left << setw(68) << title << " |" << endl;
  cout << "+" << string(70, '-') << "+" << endl;
}

void print_subheader(const string& subtitle)
{
  cout << "\n  " << subtitle << endl;
  cout << "  " << string(subtitle.length(), '-') << endl;
}

void print_arena_status(const MapArena& arena, const string& label)
{
  cout << "  " << label << ":" << endl;
  cout << "    Size (committed): " << arena.size() << " bytes" << endl;
  cout << "    Capacity (mapped): " << arena.capacity() << " bytes" << endl;
  cout << "    Available: " << arena.avail() << " bytes" << endl;
  cout << "    Is empty: " << (arena.empty() ? "yes" : "no") << endl;
}

// ============================================================================
// Example 1: Basic Arena Operations
// ============================================================================

void demo_basic_operations()
{
  print_header("Example 1: Basic Arena Operations");
  
  const string arena_file = "/tmp/aleph_arena_basic.dat";
  
  // Always start fresh
  fs::remove(arena_file);
  
  MapArena arena(arena_file);
  
  print_subheader("Initial state");
  print_arena_status(arena, "New arena");
  
  print_subheader("Reserve and commit memory");
  
  // Reserve space for a string
  const char* message = "Hola desde Colombia!";
  size_t msg_len = strlen(message) + 1;
  
  char* ptr = arena.reserve(msg_len);
  if (ptr) {
    memcpy(ptr, message, msg_len);
    arena.commit(msg_len);
    cout << "  Stored: \"" << message << "\" (" << msg_len << " bytes)" << endl;
  }
  
  // Store more data
  const char* cities[] = {"Bogota", "Medellin", "Cali", "Barranquilla"};
  for (const char* city : cities) {
    size_t len = strlen(city) + 1;
    char* p = arena.reserve(len);
    if (p) {
      memcpy(p, city, len);
      arena.commit(len);
    }
  }
  
  print_arena_status(arena, "After storing data");
  
  print_subheader("Reading stored strings");
  
  cout << "  Stored strings:" << endl;
  char* read_ptr = arena.begin();
  while (read_ptr < arena.end()) {
    cout << "    -> \"" << read_ptr << "\"" << endl;
    read_ptr += strlen(read_ptr) + 1;
  }
  
  // Sync to ensure persistence
  arena.sync();
  cout << "\n  Data synced to disk" << endl;
  
  // Cleanup
  fs::remove(arena_file);
}

// ============================================================================
// Example 2: Storing Structured Data
// ============================================================================

struct CityRecord {
  char name[32];
  int population;    // thousands
  double area;       // km²
  int altitude;      // meters
};

void demo_structured_data()
{
  print_header("Example 2: Storing Structured Data");
  
  const string arena_file = "/tmp/aleph_arena_struct.dat";
  fs::remove(arena_file);
  
  MapArena arena(arena_file);
  
  print_subheader("Store city records");
  
  // Colombian city data
  CityRecord cities[] = {
    {"Bogota", 8281, 1775.98, 2640},
    {"Medellin", 2569, 380.64, 1495},
    {"Cali", 2228, 564.33, 1018},
    {"Barranquilla", 1274, 154.00, 18},
    {"Cartagena", 1047, 609.10, 2}
  };
  
  size_t count = sizeof(cities) / sizeof(cities[0]);
  
  // Store the count first
  char* ptr = arena.reserve(sizeof(size_t));
  memcpy(ptr, &count, sizeof(size_t));
  arena.commit(sizeof(size_t));
  
  // Store each record
  for (const auto& city : cities) {
    ptr = arena.reserve(sizeof(CityRecord));
    memcpy(ptr, &city, sizeof(CityRecord));
    arena.commit(sizeof(CityRecord));
  }
  
  print_arena_status(arena, "After storing records");
  
  print_subheader("Read and display records");
  
  // Read count
  char* read_ptr = arena.begin();
  size_t stored_count;
  memcpy(&stored_count, read_ptr, sizeof(size_t));
  read_ptr += sizeof(size_t);
  
  cout << "\n  Retrieved " << stored_count << " city records:" << endl;
  cout << "  " << string(60, '-') << endl;
  cout << "  " << left << setw(15) << "City" 
       << right << setw(10) << "Pop (k)"
       << setw(12) << "Area (km2)"
       << setw(12) << "Alt (m)" << endl;
  cout << "  " << string(60, '-') << endl;
  
  for (size_t i = 0; i < stored_count; ++i) {
    CityRecord rec;
    memcpy(&rec, read_ptr, sizeof(CityRecord));
    read_ptr += sizeof(CityRecord);
    
    cout << "  " << left << setw(15) << rec.name
         << right << setw(10) << rec.population
         << setw(12) << fixed << setprecision(2) << rec.area
         << setw(12) << rec.altitude << endl;
  }
  
  fs::remove(arena_file);
}

// ============================================================================
// Example 3: Arena Growth
// ============================================================================

void demo_arena_growth()
{
  print_header("Example 3: Arena Growth (Automatic Remapping)");
  
  const string arena_file = "/tmp/aleph_arena_growth.dat";
  fs::remove(arena_file);
  
  MapArena arena(arena_file);
  
  cout << "\n  Initial capacity: " << arena.capacity() << " bytes" << endl;
  cout << "  (Initial region size: " << MapArena::initial_rgn_size << " bytes)" << endl;
  
  print_subheader("Allocate beyond initial capacity");
  
  // Keep track of capacity changes
  size_t prev_capacity = arena.capacity();
  int growth_count = 0;
  
  // Allocate chunks until we've grown several times
  const size_t chunk_size = 1000;
  
  for (int i = 0; i < 20; ++i) {
    char* ptr = arena.reserve(chunk_size);
    if (ptr) {
      // Fill with pattern
      memset(ptr, 'A' + (i % 26), chunk_size);
      arena.commit(chunk_size);
      
      if (arena.capacity() > prev_capacity) {
        growth_count++;
        cout << "  Growth #" << growth_count 
             << ": " << prev_capacity << " -> " << arena.capacity() 
             << " bytes (after " << arena.size() << " allocated)" << endl;
        prev_capacity = arena.capacity();
      }
    }
  }
  
  print_subheader("Final state");
  print_arena_status(arena, "Arena after growth");
  
  // Verify data integrity
  cout << "\n  Verifying data integrity..." << endl;
  char* ptr = arena.begin();
  bool valid = true;
  for (int i = 0; i < 20 && valid; ++i) {
    char expected = 'A' + (i % 26);
    for (size_t j = 0; j < chunk_size && valid; ++j) {
      if (ptr[j] != expected) {
        valid = false;
        cout << "  ERROR: Data corruption at chunk " << i << endl;
      }
    }
    ptr += chunk_size;
  }
  if (valid)
    cout << "  All data verified successfully!" << endl;
  
  fs::remove(arena_file);
}

// ============================================================================
// Example 4: Log Buffer Pattern
// ============================================================================

void demo_log_buffer()
{
  print_header("Example 4: Log Buffer Pattern");
  
  const string arena_file = "/tmp/aleph_arena_log.dat";
  fs::remove(arena_file);
  
  MapArena arena(arena_file);
  
  print_subheader("Write log entries");
  
  // Simulate log entries with timestamps
  const char* log_entries[] = {
    "[2024-01-15 08:00:00] Sistema iniciado en Bogota",
    "[2024-01-15 08:00:01] Conexion con servidor Medellin",
    "[2024-01-15 08:00:02] Usuario: Juan Perez",
    "[2024-01-15 08:00:05] Transaccion #1001: $150,000 COP",
    "[2024-01-15 08:00:07] Sincronizacion con Cali",
    "[2024-01-15 08:00:10] Backup iniciado",
    "[2024-01-15 08:00:15] Backup completado",
    "[2024-01-15 08:00:20] Alerta: Memoria al 75%"
  };
  
  size_t num_entries = sizeof(log_entries) / sizeof(log_entries[0]);
  
  for (const char* entry : log_entries) {
    size_t len = strlen(entry) + 1;
    char* ptr = arena.reserve(len);
    if (ptr) {
      memcpy(ptr, entry, len);
      arena.commit(len);
    }
  }
  
  cout << "  Written " << num_entries << " log entries" << endl;
  print_arena_status(arena, "Log buffer");
  
  print_subheader("Read log entries");
  
  cout << "\n  Log contents:" << endl;
  cout << "  " << string(55, '-') << endl;
  
  char* ptr = arena.begin();
  int count = 0;
  while (ptr < arena.end()) {
    cout << "  " << ptr << endl;
    ptr += strlen(ptr) + 1;
    count++;
  }
  
  cout << "  " << string(55, '-') << endl;
  cout << "  Total entries: " << count << endl;
  
  fs::remove(arena_file);
}

// ============================================================================
// Example 5: Move Semantics
// ============================================================================

void demo_move_semantics()
{
  print_header("Example 5: Move Semantics");
  
  const string arena_file = "/tmp/aleph_arena_move.dat";
  fs::remove(arena_file);
  
  print_subheader("Create and populate arena");
  
  MapArena arena1(arena_file);
  
  const char* data = "Datos importantes de Colombia";
  char* ptr = arena1.reserve(strlen(data) + 1);
  memcpy(ptr, data, strlen(data) + 1);
  arena1.commit(strlen(data) + 1);
  
  cout << "  arena1 size: " << arena1.size() << endl;
  cout << "  arena1 is_initialized: " << arena1.is_initialized() << endl;
  
  print_subheader("Move construction");
  
  MapArena arena2(std::move(arena1));
  
  cout << "  After move construction:" << endl;
  // Shows on purpose the state that the move leaves
  // cppcheck-suppress accessMoved
  cout << "    arena1 is_initialized: " << arena1.is_initialized() << endl;
  cout << "    arena2 is_initialized: " << arena2.is_initialized() << endl;
  cout << "    arena2 size: " << arena2.size() << endl;
  cout << "    arena2 data: \"" << arena2.begin() << "\"" << endl;
  
  print_subheader("Move assignment");
  
  MapArena arena3;
  cout << "  arena3 (before): is_initialized = " << arena3.is_initialized() << endl;
  
  arena3 = std::move(arena2);
  
  cout << "  After move assignment:" << endl;
  // Shows on purpose the state that the move leaves
  // cppcheck-suppress accessMoved
  cout << "    arena2 is_initialized: " << arena2.is_initialized() << endl;
  cout << "    arena3 is_initialized: " << arena3.is_initialized() << endl;
  cout << "    arena3 data: \"" << arena3.begin() << "\"" << endl;
  
  fs::remove(arena_file);
}

// ============================================================================
// Example 6: Memory Statistics
// ============================================================================

void demo_memory_stats()
{
  print_header("Example 6: Memory Statistics and Efficiency");
  
  const string arena_file = "/tmp/aleph_arena_stats.dat";
  fs::remove(arena_file);
  
  MapArena arena(arena_file);
  
  print_subheader("Arena efficiency analysis");
  
  // Simulate various allocation sizes
  int allocations[] = {10, 50, 100, 500, 1000, 2000};
  
  cout << "\n  Allocation pattern analysis:" << endl;
  cout << "  " << string(50, '-') << endl;
  cout << "  " << setw(10) << "Alloc Size" 
       << setw(12) << "Committed"
       << setw(12) << "Capacity"
       << setw(15) << "Utilization" << endl;
  cout << "  " << string(50, '-') << endl;
  
  for (int size : allocations) {
    char* ptr = arena.reserve(size);
    if (ptr) {
      memset(ptr, 'X', size);
      arena.commit(size);
      
      double utilization = 100.0 * arena.size() / arena.capacity();
      
      cout << "  " << setw(10) << size 
           << setw(12) << arena.size()
           << setw(12) << arena.capacity()
           << setw(14) << fixed << setprecision(1) << utilization << "%" << endl;
    }
  }
  
  print_subheader("Debug output");
  cout << arena << endl;
  
  fs::remove(arena_file);
}

// ============================================================================
// Main
// ============================================================================

int main()
{
  cout << "\n";
  cout << "========================================================================" << endl;
  cout << "        ALEPH-W MAP ARENA EXAMPLE" << endl;
  cout << "        Memory-Mapped File Arena Allocator" << endl;
  cout << "========================================================================" << endl;
  
  demo_basic_operations();
  demo_structured_data();
  demo_arena_growth();
  demo_log_buffer();
  demo_move_semantics();
  demo_memory_stats();
  
  cout << "\n";
  cout << "========================================================================" << endl;
  cout << "                    Example completed successfully!" << endl;
  cout << "========================================================================" << endl;
  cout << endl;
  
  return 0;
}
