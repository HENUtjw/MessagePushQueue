#pragma once
#ifndef THREADSAFEQUEUE_HPP
#define THREADSAFEQUEUE_HPP

#include <memory>

namespace TJW
{    
    template<typename T>
    class ThreadSafeQueue
    {
    public:
        ThreadSafeQueue() = default;
        virtual ~ThreadSafeQueue() = default;

        ThreadSafeQueue(const ThreadSafeQueue&) = delete;
        ThreadSafeQueue(ThreadSafeQueue&&) = delete;
        ThreadSafeQueue& operator=(const ThreadSafeQueue&) = delete;
        ThreadSafeQueue& operator=(ThreadSafeQueue&&) = delete;


        virtual std::shared_ptr<T> try_pop() = 0;
        virtual bool try_pop(T& value) = 0;
        virtual std::shared_ptr<T> wait_and_pop() = 0;
        virtual void wait_and_pop(T& value) = 0;
        virtual void push(T new_value) = 0;
        virtual bool empty() const = 0;
    };
}

#endif