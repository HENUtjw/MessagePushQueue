#pragma once
#ifndef DEFAULTQUEUE_HPP
#define DEFAULTQUEUE_HPP

#include "ThreadSafeQueue.hpp"
#include <memory>
#include <mutex>
#include <condition_variable>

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
        virtual ~DefaultQueue() = default;

        DefaultQueue(const DefaultQueue&) = delete;
        DefaultQueue& operator=(const DefaultQueue&) = delete;

        virtual std::shared_ptr<T> try_pop() override;
        virtual bool try_pop(T& value) override;
        virtual std::shared_ptr<T> wait_and_pop() override;
        virtual void wait_and_pop(T& value) override;
        virtual void push(T new_value) override;
        virtual bool empty() const override;
    };

    template<typename T>
    void DefaultQueue<T>::push(T new_value)
    {
        std::shared_ptr<T> new_data(std::make_shared<T>(std::move(new_value)));
        std::unique_ptr<Node> p(new Node);
        {
            std::lock_guard tail_lock(tail_mutex);
            tail->data = std::move(new_data);
            Node* const new_tail = p.get();
            tail->next = std::move(p);
            tail = new_tail;
        }
        data_cond.notify_one();
    }

    template<typename T>
    const typename DefaultQueue<T>::Node* const DefaultQueue<T>::get_tail() const
    {
        std::lock_guard tail_lock(tail_mutex);
        return tail;
    }

    template<typename T>
    std::unique_ptr<typename DefaultQueue<T>::Node> DefaultQueue<T>::pop_head()
    {
        std::unique_ptr<Node> old_head = std::move(head);
        head = std::move(old_head->next);
        return old_head;
    }

    template<typename T>
    std::unique_lock<std::mutex> DefaultQueue<T>::wait_for_data()
    {
        std::unique_lock head_lock(head_mutex);
        data_cond.wait(head_lock, [this]() { return head.get() != get_tail(); });
        return head_lock;
    }

    template<typename T>
    std::unique_ptr<typename DefaultQueue<T>::Node> DefaultQueue<T>::wait_pop_head()
    {
        auto head_lock = wait_for_data();
        return pop_head();
    }

    template<typename T>
    std::unique_ptr<typename DefaultQueue<T>::Node> DefaultQueue<T>::wait_pop_head(T& value)
    {
        auto head_lock = wait_for_data();
        value = std::move(*head->data);
        return pop_head();
    }

    template<typename T>
    std::shared_ptr<T> DefaultQueue<T>::wait_and_pop()
    {
        auto old_head = wait_pop_head();
        return old_head->data;
    }

    template<typename T>
    void DefaultQueue<T>::wait_and_pop(T& value)
    {
        auto old_head = wait_pop_head(value);
    }

    template<typename T>
    std::unique_ptr<typename DefaultQueue<T>::Node> DefaultQueue<T>::try_pop_head()
    {
        std::lock_guard head_lock(head_mutex);
        if (head.get() == get_tail())
        {
            return std::unique_ptr<Node>();
        }
        return pop_head();
    }

    template<typename T>
    std::unique_ptr<typename DefaultQueue<T>::Node> DefaultQueue<T>::try_pop_head(T& value)
    {
        std::lock_guard head_lock(head_mutex);
        if (head.get() == get_tail())
        {
            return std::unique_ptr<Node>();
        }
        value = std::move(*head->data);
        return pop_head();
    }

    template<typename T>
    std::shared_ptr<T> DefaultQueue<T>::try_pop()
    {
        auto old_head = try_pop_head();
        return old_head ? old_head->data : std::shared_ptr<T>();
    }

    template<typename T>
    bool DefaultQueue<T>::try_pop(T& value)
    {
        auto old_head = try_pop_head(value);
        return old_head != nullptr;
    }

    template<typename T>
    bool DefaultQueue<T>::empty() const
    {
        std::lock_guard head_lock(head_mutex);
        return head.get() == get_tail();
    }
}

#endif