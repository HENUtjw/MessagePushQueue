#pragma once
#ifndef DEFAULTQUEUE_H
#define DEFAULTQUEUE_H

#include "ThreadSafeQueue.hpp"

namespace TJW
{
    template<typename T>
    class DefaultQueue : public ThreadSafeQueue<T>
    {
    private:
        struct Node
        {
            std::shared_ptr<T> data;
            std::unique_ptr<Node> next;
        };

        mutable std::mutex head_mutex;
        std::unique_ptr<Node> head;
        mutable std::mutex tail_mutex;
        Node* tail;
        std::condition_variable data_cond;

        const Node* const get_tail() const;
        std::unique_ptr<Node> pop_head();
        std::unique_lock<std::mutex> wait_for_data();
        std::unique_ptr<Node> wait_pop_head();
        std::unique_ptr<Node> wait_pop_head(T& value);
        std::unique_ptr<Node> try_pop_head();
        std::unique_ptr<Node> try_pop_head(T& value);

    public:
        DefaultQueue() : head(new Node), tail(head.get()) {}
        ~DefaultQueue() = default;

        DefaultQueue(const ThreadSafeQueue&) = delete;
        DefaultQueue& operator=(const ThreadSafeQueue&) = delete;

        std::shared_ptr<T> try_pop() override;
        bool try_pop(T& value) override;
        std::shared_ptr<T> wait_and_pop() override;
        void wait_and_pop(T& value) override;
        void push(T new_value) override;
        bool empty() const override;
    };
}

#endif