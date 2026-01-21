/**
 * Project Hindsight - Ring Buffer Test
 *
 * Unit tests for the RingBuffer template class.
 */

#include <iostream>
#include <cassert>
#include <string>

#include "../src/utils/ring_buffer.h"

using namespace hindsight::utils;

/**
 * Test basic push and access operations.
 */
void test_basic_operations()
{
    std::cout << "[TEST] Basic operations..." << std::endl;

    RingBuffer<int, 5> buf;

    // Initially empty
    assert(buf.empty() && "Buffer should be empty initially");
    assert(buf.size() == 0 && "Size should be 0");
    assert(buf.capacity() == 5 && "Capacity should be 5");
    assert(!buf.full() && "Buffer should not be full");

    // Push elements
    buf.push_back(10);
    buf.push_back(20);
    buf.push_back(30);

    assert(buf.size() == 3 && "Size should be 3");
    assert(!buf.empty() && "Buffer should not be empty");
    assert(!buf.full() && "Buffer should not be full yet");

    // Access elements
    assert(buf.front() == 10 && "Front should be 10");
    assert(buf.back() == 30 && "Back should be 30");
    assert(buf[0] == 10 && "buf[0] should be 10");
    assert(buf[1] == 20 && "buf[1] should be 20");
    assert(buf[2] == 30 && "buf[2] should be 30");
    assert(buf.at(1) == 20 && "buf.at(1) should be 20");

    std::cout << "[PASS] Basic operations" << std::endl;
}

/**
 * Test buffer overflow (circular behavior).
 */
void test_circular_behavior()
{
    std::cout << "[TEST] Circular behavior..." << std::endl;

    RingBuffer<int, 3> buf;

    buf.push_back(1);
    buf.push_back(2);
    buf.push_back(3);

    assert(buf.full() && "Buffer should be full");
    assert(buf.size() == 3 && "Size should be 3");

    // Push more - should overwrite oldest
    buf.push_back(4);
    assert(buf.size() == 3 && "Size should still be 3");
    assert(buf.front() == 2 && "Front should now be 2 (1 was overwritten)");
    assert(buf.back() == 4 && "Back should be 4");
    assert(buf[0] == 2 && "buf[0] should be 2");
    assert(buf[1] == 3 && "buf[1] should be 3");
    assert(buf[2] == 4 && "buf[2] should be 4");

    buf.push_back(5);
    buf.push_back(6);
    assert(buf[0] == 4 && "After more pushes, buf[0] should be 4");
    assert(buf[1] == 5 && "buf[1] should be 5");
    assert(buf[2] == 6 && "buf[2] should be 6");

    std::cout << "[PASS] Circular behavior" << std::endl;
}

/**
 * Test pop_front operation.
 */
void test_pop_front()
{
    std::cout << "[TEST] Pop front..." << std::endl;

    RingBuffer<int, 5> buf;

    buf.push_back(100);
    buf.push_back(200);
    buf.push_back(300);

    int val = buf.pop_front();
    assert(val == 100 && "Popped value should be 100");
    assert(buf.size() == 2 && "Size should be 2 after pop");
    assert(buf.front() == 200 && "New front should be 200");

    val = buf.pop_front();
    assert(val == 200 && "Second popped value should be 200");
    assert(buf.size() == 1 && "Size should be 1");

    val = buf.pop_front();
    assert(val == 300 && "Third popped value should be 300");
    assert(buf.empty() && "Buffer should be empty");

    // Test exception on empty pop
    bool exceptionThrown = false;
    try
    {
        buf.pop_front();
    }
    catch (const std::out_of_range &)
    {
        exceptionThrown = true;
    }
    assert(exceptionThrown && "Should throw on pop from empty buffer");

    std::cout << "[PASS] Pop front" << std::endl;
}

/**
 * Test clear operation.
 */
void test_clear()
{
    std::cout << "[TEST] Clear..." << std::endl;

    RingBuffer<int, 5> buf;

    buf.push_back(1);
    buf.push_back(2);
    buf.push_back(3);

    buf.clear();
    assert(buf.empty() && "Buffer should be empty after clear");
    assert(buf.size() == 0 && "Size should be 0 after clear");

    // Can still use after clear
    buf.push_back(10);
    assert(buf.size() == 1 && "Should work after clear");
    assert(buf.front() == 10 && "Value should be correct");

    std::cout << "[PASS] Clear" << std::endl;
}

/**
 * Test aggregate functions.
 */
void test_aggregates()
{
    std::cout << "[TEST] Aggregate functions..." << std::endl;

    RingBuffer<int, 10> buf;

    buf.push_back(10);
    buf.push_back(20);
    buf.push_back(30);
    buf.push_back(40);
    buf.push_back(50);

    assert(buf.sum() == 150 && "Sum should be 150");
    assert(buf.average<double>() == 30.0 && "Average should be 30.0");
    assert(buf.min() == 10 && "Min should be 10");
    assert(buf.max() == 50 && "Max should be 50");

    // Test with wrap-around
    RingBuffer<int, 3> smallBuf;
    smallBuf.push_back(1);
    smallBuf.push_back(2);
    smallBuf.push_back(3);
    smallBuf.push_back(4); // Overwrites 1
    smallBuf.push_back(5); // Overwrites 2

    assert(smallBuf.sum() == 12 && "Sum should be 3+4+5=12");
    assert(smallBuf.min() == 3 && "Min should be 3");
    assert(smallBuf.max() == 5 && "Max should be 5");

    std::cout << "[PASS] Aggregate functions" << std::endl;
}

/**
 * Test iterator functionality.
 */
void test_iterators()
{
    std::cout << "[TEST] Iterators..." << std::endl;

    RingBuffer<int, 5> buf;

    buf.push_back(1);
    buf.push_back(2);
    buf.push_back(3);

    // Range-based for loop
    int sum = 0;
    for (int val : buf)
    {
        sum += val;
    }
    assert(sum == 6 && "Iterator sum should be 6");

    // std::algorithm compatibility
    auto it = std::find(buf.begin(), buf.end(), 2);
    assert(it != buf.end() && "Should find value 2");
    assert(*it == 2 && "Found value should be 2");

    std::cout << "[PASS] Iterators" << std::endl;
}

/**
 * Test copyToArray function.
 */
void test_copy_to_array()
{
    std::cout << "[TEST] Copy to array..." << std::endl;

    RingBuffer<int, 5> buf;

    buf.push_back(10);
    buf.push_back(20);
    buf.push_back(30);

    int arr[10] = {0};
    size_t copied = buf.copyToArray(arr, 10);

    assert(copied == 3 && "Should copy 3 elements");
    assert(arr[0] == 10 && "arr[0] should be 10");
    assert(arr[1] == 20 && "arr[1] should be 20");
    assert(arr[2] == 30 && "arr[2] should be 30");

    // Partial copy
    copied = buf.copyToArray(arr, 2);
    assert(copied == 2 && "Should copy only 2 elements");

    std::cout << "[PASS] Copy to array" << std::endl;
}

/**
 * Test with non-trivial types.
 */
void test_string_buffer()
{
    std::cout << "[TEST] String buffer..." << std::endl;

    RingBuffer<std::string, 3> buf;

    buf.push_back("Hello");
    buf.push_back("World");
    buf.push_back("Test");

    assert(buf.front() == "Hello" && "Front should be Hello");
    assert(buf.back() == "Test" && "Back should be Test");

    buf.push_back("New"); // Overwrites "Hello"
    assert(buf.front() == "World" && "After overflow, front should be World");

    std::cout << "[PASS] String buffer" << std::endl;
}

/**
 * Test exception handling.
 */
void test_exceptions()
{
    std::cout << "[TEST] Exception handling..." << std::endl;

    RingBuffer<int, 3> buf;

    // Access on empty buffer
    bool exceptionThrown = false;
    try
    {
        buf.front();
    }
    catch (const std::out_of_range &)
    {
        exceptionThrown = true;
    }
    assert(exceptionThrown && "front() should throw on empty buffer");

    exceptionThrown = false;
    try
    {
        buf.back();
    }
    catch (const std::out_of_range &)
    {
        exceptionThrown = true;
    }
    assert(exceptionThrown && "back() should throw on empty buffer");

    exceptionThrown = false;
    try
    {
        buf.at(0);
    }
    catch (const std::out_of_range &)
    {
        exceptionThrown = true;
    }
    assert(exceptionThrown && "at() should throw on empty buffer");

    buf.push_back(1);
    exceptionThrown = false;
    try
    {
        buf.at(5); // Out of bounds
    }
    catch (const std::out_of_range &)
    {
        exceptionThrown = true;
    }
    assert(exceptionThrown && "at() should throw on out of bounds");

    std::cout << "[PASS] Exception handling" << std::endl;
}

/**
 * Main test runner.
 */
int main()
{
    std::cout << "========================================" << std::endl;
    std::cout << "  Project Hindsight - Ring Buffer Tests" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << std::endl;

    int passed = 0;
    int failed = 0;

    try
    {
        test_basic_operations();
        passed++;

        test_circular_behavior();
        passed++;

        test_pop_front();
        passed++;

        test_clear();
        passed++;

        test_aggregates();
        passed++;

        test_iterators();
        passed++;

        test_copy_to_array();
        passed++;

        test_string_buffer();
        passed++;

        test_exceptions();
        passed++;
    }
    catch (const std::exception &e)
    {
        std::cerr << "[FAIL] Unexpected exception: " << e.what() << std::endl;
        failed++;
    }

    std::cout << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "  Results: " << passed << " passed, " << failed << " failed" << std::endl;
    std::cout << "========================================" << std::endl;

    return (failed > 0) ? 1 : 0;
}
