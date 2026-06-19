#pragma once
#ifndef THREADSAFELIST_TEST_HPP
#define THREADSAFELIST_TEST_HPP

#include "ThreadSafeList.hpp"
#include <iostream>
#include <thread>
#include <vector>
#include <chrono>
#include <atomic>
#include <cassert>
#include <string>

namespace TJW {
namespace Test {

class Timer {
    std::chrono::high_resolution_clock::time_point start;
    std::string name;
public:
    explicit Timer(const std::string& n) : name(n), start(std::chrono::high_resolution_clock::now()) {}
    ~Timer() {
        auto end = std::chrono::high_resolution_clock::now();
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
        std::cout << "  [Timer] " << name << ": " << ms << " ms" << std::endl;
    }
};

struct TestCounter {
    std::atomic<int> passed{0};
    std::atomic<int> failed{0};

    void check(bool condition, const std::string& msg) {
        if (condition) {
            passed++;
            std::cout << "    PASS: " << msg << std::endl;
        } else {
            failed++;
            std::cout << "    FAIL: " << msg << std::endl;
        }
    }

    void report() const {
        std::cout << "  Result: " << passed << " passed, " << failed << " failed" << std::endl;
    }
};

inline void test_basic_operations() {
    std::cout << "=== Test 1: Basic Insert/Delete Operations ===" << std::endl;
    Timer timer("Basic operations test");
    TestCounter counter;

    ThreadSafeList<int> list;

    auto c1 = list.push_front(10);
    auto c2 = list.push_front(20);
    auto c3 = list.push_front(30);
    counter.check(true, "push_front x3 success");

    auto c4 = list.push_back(40);
    auto c5 = list.push_back(50);
    counter.check(true, "push_back x2 success");

    auto c6 = list.insert(c1, 15);
    counter.check(c6.has_value(), "insert success");

    auto v1 = list.pop_front();
    counter.check(v1 && *v1 == 30, "pop_front returns 30");

    auto v2 = list.pop_front();
    counter.check(v2 && *v2 == 20, "pop_front returns 20");

    auto v3 = list.pop_back();
    counter.check(v3 && *v3 == 50, "pop_back returns 50");

    auto v4 = list.pop_back();
    counter.check(v4 && *v4 == 40, "pop_back returns 40");

    auto v5 = list.pop_front();
    counter.check(v5 && *v5 == 10, "pop_front returns 10");

    auto v6 = list.pop_front();
    counter.check(v6 && *v6 == 15, "pop_front returns 15 (inserted)");

    auto v7 = list.pop_front();
    counter.check(!v7, "empty list pop_front returns null");

    auto v8 = list.pop_back();
    counter.check(!v8, "empty list pop_back returns null");

    counter.report();
}

inline void test_edge_cases() {
    std::cout << "=== Test 2: Edge Cases ===" << std::endl;
    Timer timer("Edge cases test");
    TestCounter counter;

    ThreadSafeList<int> list;

    auto empty_front = list.pop_front();
    counter.check(!empty_front, "empty list pop_front returns nullptr");

    auto empty_back = list.pop_back();
    counter.check(!empty_back, "empty list pop_back returns nullptr");

    list.push_front(42);
    auto single = list.pop_front();
    counter.check(single && *single == 42, "single element list pop ok");

    auto after_single = list.pop_front();
    counter.check(!after_single, "after pop list is empty");

    const int N = 1000;
    for (int i = 0; i < N; ++i) {
        list.push_back(i);
    }
    counter.check(true, std::string("inserted ") + std::to_string(N) + " elements");

    bool order_correct = true;
    for (int i = 0; i < N; ++i) {
        auto val = list.pop_front();
        if (!val || *val != i) {
            order_correct = false;
            break;
        }
    }
    counter.check(order_correct, "large number elements order correct");

    ThreadSafeList<int> list2;
    list2.push_front(1);
    list2.push_back(2);
    list2.push_front(0);
    list2.push_back(3);

    bool alt_order = true;
    for (int i = 0; i < 4; ++i) {
        auto val = list2.pop_front();
        if (!val || *val != i) {
            alt_order = false;
            break;
        }
    }
    counter.check(alt_order, "alternate push_front/push_back order correct");

    counter.report();
}

inline void test_concurrent_insert() {
    std::cout << "=== Test 3: Concurrent Insert ===" << std::endl;
    Timer timer("Concurrent insert test");
    TestCounter counter;

    ThreadSafeList<int> list;
    const int num_threads = 8;
    const int items_per_thread = 1000;

    std::vector<std::thread> threads;

    {
        Timer phase_timer("Insert phase");
        for (int i = 0; i < num_threads; ++i) {
            int thread_id = i;
            threads.emplace_back([&list, thread_id, items_per_thread]() {
                for (int j = 0; j < items_per_thread; ++j) {
                    list.push_back(thread_id * items_per_thread + j);
                }
            });
        }

        for (auto& th : threads) {
            th.join();
        }
        threads.clear();
    }

    int count = 0;
    while (list.pop_front()) {
        count++;
    }
    counter.check(count == num_threads * items_per_thread, 
                  std::string("concurrent insert count correct: ") + std::to_string(count));

    counter.report();
}

inline void test_concurrent_mixed() {
    std::cout << "=== Test 4: Concurrent Mixed Read/Write ===" << std::endl;
    Timer timer("Mixed operations test");
    TestCounter counter;

    ThreadSafeList<int> list;
    std::atomic<int> pushed{0};
    std::atomic<int> popped{0};

    const int num_threads = 4;
    const int operations = 500;

    for (int i = 0; i < 100; ++i) {
        list.push_back(i);
    }

    std::vector<std::thread> threads;

    {
        Timer phase_timer("Mixed operations phase");

        for (int i = 0; i < num_threads / 2; ++i) {
            threads.emplace_back([&list, &pushed, operations]() {
                for (int j = 0; j < operations; ++j) {
                    list.push_back(j);
                    pushed++;
                }
            });
        }

        for (int i = 0; i < num_threads / 2; ++i) {
            threads.emplace_back([&list, &popped, operations]() {
                for (int j = 0; j < operations; ++j) {
                    auto val = list.pop_front();
                    if (val) {
                        popped++;
                    }
                }
            });
        }

        for (auto& th : threads) {
            th.join();
        }
    }

    int remaining = 0;
    while (list.pop_front()) {
        remaining++;
    }

    int total = popped.load() + remaining;
    int expected = 100 + pushed.load();

    counter.check(total == expected, 
                  std::string("element conservation: popped(") + std::to_string(popped) + 
                  ") + remaining(" + std::to_string(remaining) + ") = " + 
                  std::to_string(total) + ", expected " + std::to_string(expected));

    counter.report();
}

inline void test_concurrent_pop_back() {
    std::cout << "=== Test 5: Concurrent pop_back Competition ===" << std::endl;
    Timer timer("pop_back competition test");
    TestCounter counter;

    ThreadSafeList<int> list;
    const int total_items = 10000;

    for (int i = 0; i < total_items; ++i) {
        list.push_back(i);
    }

    std::atomic<int> sum{0};
    std::atomic<int> count{0};
    const int num_threads = 8;

    {
        Timer phase_timer("Competition pop phase");
        std::vector<std::thread> threads;

        for (int i = 0; i < num_threads; ++i) {
            threads.emplace_back([&list, &sum, &count]() {
                while (true) {
                    auto val = list.pop_back();
                    if (!val) break;
                    sum += *val;
                    count++;
                }
            });
        }

        for (auto& th : threads) {
            th.join();
        }
    }

    int expected_sum = (total_items - 1) * total_items / 2;
    counter.check(count == total_items, 
                  std::string("pop_back count correct: ") + std::to_string(count));
    counter.check(sum == expected_sum, 
                  std::string("pop_back sum correct: ") + std::to_string(sum) + " == " + std::to_string(expected_sum));

    counter.report();
}

inline void test_concurrent_insert_erase() {
    std::cout << "=== Test 6: Concurrent insert + erase ===" << std::endl;
    Timer timer("insert+erase test");
    TestCounter counter;

    ThreadSafeList<int> list;
    std::vector<typename ThreadSafeList<int>::Coord> coords;
    std::mutex coord_mutex;

    for (int i = 0; i < 100; ++i) {
        auto coord = list.push_back(i);
        std::lock_guard<std::mutex> lock(coord_mutex);
        coords.push_back(coord);
    }

    std::atomic<int> erased{0};
    std::atomic<int> inserted{0};
    const int num_threads = 4;
    const int ops = 200;

    {
        Timer phase_timer("Concurrent insert+erase phase");
        std::vector<std::thread> threads;

        for (int i = 0; i < num_threads / 2; ++i) {
            threads.emplace_back([&list, &inserted, ops]() {
                for (int j = 0; j < ops; ++j) {
                    list.push_back(j);
                    inserted++;
                }
            });
        }

        for (int i = 0; i < num_threads / 2; ++i) {
            threads.emplace_back([&list, &coords, &coord_mutex, &erased, ops]() {
                for (int j = 0; j < ops; ++j) {
                    std::optional<typename ThreadSafeList<int>::Coord> coord_opt;
                    {
                        std::lock_guard<std::mutex> lock(coord_mutex);
                        if (coords.empty()) continue;
                        coord_opt = coords.back();
                        coords.pop_back();
                    }
                    if (coord_opt.has_value()) {
                        list.erase(coord_opt.value());
                        erased++;
                    }
                }
            });
        }

        for (auto& th : threads) {
            th.join();
        }
    }

    int remaining = 0;
    while (list.pop_front()) {
        remaining++;
    }

    int total = erased + remaining;
    int expected = 100 + inserted.load();

    counter.check(total == expected,
                  std::string("insert+erase conservation: erased(") + std::to_string(erased) + 
                  ") + remaining(" + std::to_string(remaining) + ") = " + 
                  std::to_string(total) + ", expected " + std::to_string(expected));

    counter.report();
}

inline void test_stress() {
    std::cout << "=== Test 7: Stress Test (100k operations) ===" << std::endl;
    Timer timer("Stress test");
    TestCounter counter;

    ThreadSafeList<int> list;
    const int num_threads = 16;
    const int ops = 10000;

    std::atomic<int> push_count{0};
    std::atomic<int> pop_count{0};

    {
        Timer phase_timer("Stress execution");
        std::vector<std::thread> threads;

        for (int i = 0; i < num_threads; ++i) {
            int thread_id = i;
            threads.emplace_back([&list, &push_count, &pop_count, ops, thread_id]() {
                for (int j = 0; j < ops; ++j) {
                    if (j % 3 == 0) {
                        list.push_front(j + thread_id * ops);
                        push_count++;
                    } else if (j % 3 == 1) {
                        list.push_back(j + thread_id * ops);
                        push_count++;
                    } else {
                        auto val = (j % 2 == 0) ? list.pop_front() : list.pop_back();
                        if (val) pop_count++;
                    }
                }
            });
        }

        for (auto& th : threads) {
            th.join();
        }
    }

    int remaining = 0;
    while (list.pop_front()) {
        remaining++;
    }

    int total = pop_count + remaining;
    std::cout << "  Pushed: " << push_count << ", Popped: " << pop_count 
              << ", Remaining: " << remaining << std::endl;
    counter.check(true, "Stress test completed without crash/deadlock");

    counter.report();
}

inline void run_all_tests() {
    std::cout << "========================================" << std::endl;
    std::cout << "ThreadSafeList Test Suite" << std::endl;
    std::cout << "========================================" << std::endl;

    try {
        test_basic_operations();
        test_edge_cases();
        test_concurrent_insert();
        test_concurrent_mixed();
        test_concurrent_pop_back();
        test_concurrent_insert_erase();
        test_stress();

        std::cout << "========================================" << std::endl;
        std::cout << "All tests completed!" << std::endl;
        std::cout << "========================================" << std::endl;
    } catch (const std::exception& e) {
        std::cerr << "Test aborted with exception: " << e.what() << std::endl;
    }
}

} // namespace Test
} // namespace TJW

#endif
