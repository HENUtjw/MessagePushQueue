# MessagePushQueue

A C++20 coroutine-based message queue with deferred matching, built on a fine-grained lock doubly-linked list.

## Overview

`MessagePushQueue` decouples message production from consumption through an external event loop. Producers push messages, consumers await them via C++20 coroutines, and an external `trigger()` call performs batch matching.

## Architecture

```
┌─────────────┐     push()      ┌─────────────────┐
│  Producers  │ ──────────────► │   dataQueue     │
│  (any thread)│                 │  (ThreadSafeList)│
└─────────────┘                 └─────────────────┘
                                       ▲
                                       │ trigger()
┌─────────────┐     subscribe() ┌──────┴──────────┐
│  Consumers  │ ──────────────► │  awaiterQueue   │
│ (coroutines)│                 │ (ThreadSafeList) │
└─────────────┘                 └─────────────────┘
                                       │
                                ┌──────┴──────────┐
                                │  Event Loop     │
                                │  (single-thread)│
                                │  calls trigger()│
                                └─────────────────┘
```

## Components

### ThreadSafeList<T>

A thread-safe doubly-linked list with per-node mutex locking.

**Features:**
- Fine-grained locking (one `std::mutex` per node)
- `Coord` handle for safe external references
- Lock-free read via `std::weak_ptr` back-links

**API:**
```cpp
Coord push_front(const T& data);
Coord push_back(const T& data);
std::optional<Coord> insert(Coord pos, const T& data);
std::shared_ptr<T> pop_front();
std::shared_ptr<T> pop_back();
void erase(Coord pos);

static std::shared_ptr<Node> makeNode(const T& data);
static Coord getCoord(std::shared_ptr<Node> node);
```

**Coord:**
```cpp
class Coord {
    bool expired() const;        // Check if node still exists
    // Default constructible, copyable, movable
};
```

### MessagePushQueue<T>

Coroutine-ready message queue with deferred matching.

**API:**
```cpp
void push(T value);                                    // Thread-safe

// Returns an Awaiter for co_await
template<typename Scheduler>
Awaiter<Scheduler> getAwaiter(Scheduler& scheduler);

void trigger();                                        // Called by event loop
```

**Awaiter:**
```cpp
bool await_ready() const noexcept;
void await_suspend(std::coroutine_handle<> handle);
std::shared_ptr<T> await_resume() noexcept;
```

## Usage

### Basic Example

```cpp
#include "MessagePushQueue.h"
#include <coroutine>
#include <iostream>

struct Scheduler {
    std::vector<std::coroutine_handle<>> handles;
    void push(std::coroutine_handle<> h) { handles.push_back(h); }
    void run_all() {
        for (auto h : handles) if (h && !h.done()) h.resume();
        handles.clear();
    }
};

TJW::MessagePushQueue<int> queue;
Scheduler scheduler;

// Consumer coroutine
task<void> consumer() {
    auto awaiter = queue.getAwaiter(scheduler);
    auto value = co_await awaiter;
    std::cout << "Received: " << *value << std::endl;
}

// Producer (any thread)
void producer() {
    queue.push(42);
}

// Event loop (single thread)
void game_loop() {
    while (running) {
        // Process frame...

        queue.trigger();        // Match messages with awaiters
        scheduler.run_all();    // Resume coroutines
    }
}
```

### Thread Safety

| Operation | Thread Safety |
|-----------|---------------|
| `push()` | Thread-safe |
| `getAwaiter()` | Thread-safe |
| `subscribe()` | Thread-safe (called internally) |
| `trigger()` | **Must be called from single thread** (event loop) |

## Design Decisions

### Why Deferred Matching?

- **No blocking**: `push()` and `subscribe()` never block
- **Batch processing**: `trigger()` processes all pending pairs in one go
- **Frame-aligned**: Natural fit for game loops, render threads, etc.
- **Reduced contention**: No global lock during production/consumption

### Why Fine-Grained Locking?

`ThreadSafeList` uses per-node mutexes instead of a global lock:
- Multiple threads can operate on different nodes concurrently
- `pop_front()` and `pop_back()` can run in parallel
- Trade-off: Higher complexity for better concurrency

## Known Limitations

1. **Trigger delay**: Messages may wait up to one `trigger()` interval
2. **No size/empty query**: Use `pop_front()` return value to check emptiness
3. **Awaiter cleanup**: Awaiters auto-unsubscribe on destruction if still pending

## Requirements

- C++20 or later
- `<coroutine>` header support
- POSIX threads or Windows threads

## License

MIT
