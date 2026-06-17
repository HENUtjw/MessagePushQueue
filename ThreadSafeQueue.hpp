#pragma once
#ifndef THREADSAFEQUEUE_H
#define THREADSAFEQUEUE_H

namespace TJW
{    
    #include <memory>
    #include <mutex>
    #include <condition_variable>

    template<typename T>
    class ThreadSafeQueue
    {
    public:
        ThreadSafeQueue() = default;
        ~ThreadSafeQueue() = default;

        ThreadSafeQueue(const ThreadSafeQueue&) = delete;
        ThreadSafeQueue(ThreadSafeQueue&&) = delete;
        ThreadSafeQueue& operator=(const ThreadSafeQueue&) = delete;
        ThreadSafeQueue& operator=(ThreadSafeQueue&&) = delete;


        std::shared_ptr<T> try_pop() = 0;
        bool try_pop(T& value) = 0;
        std::shared_ptr<T> wait_and_pop() = 0;
        void wait_and_pop(T& value) = 0;
        void push(T new_value) = 0;
        bool empty() const = 0;
    };
}

#endif