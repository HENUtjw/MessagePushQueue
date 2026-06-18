#pragma once
#ifndef MESSAGEPUSHQUEUE_HPP
#define MESSAGEPUSHQUEUE_HPP

#include "DefaultQueue.hpp"
#include <coroutine>
#include <memory>
#include <mutex>

namespace TJW
{
    template<typename T>
    class MessagePushQueue
    {
    public:
        template<typename scheduler_type>
        class Awaiter
        {
        private:
            std::shared_ptr<T> value;
            bool isReady = false;
            mutable std::mutex m;

            MessagePushQueue& messagePushQueue;
            scheduler_type& scheduler;

            std::coroutine_handle<> handle;

            void setValue(std::shared_ptr<T> _value);
        public:
            friend class MessagePushQueue<T>;

            Awaiter(MessagePushQueue& _messagePushQueue, scheduler_type& _scheduler);

            bool await_ready() const noexcept;
            void await_suspend(std::coroutine_handle<> _handle);
            std::shared_ptr<T> await_resume() noexcept;
        };

        void push(T value);

        // 需要指定调度器类型
        template<typename scheduler_type>
        Awaiter<scheduler_type> getAwaiter(scheduler_type& scheduler);

    private:
        ThreadSafeQueue<Awaiter*> awaiterQueue;
        ThreadSafeQueue<T> dataQueue;

        void subscribe(Awaiter* awaiter);
        void unsubscribe(Awaiter* awaiter);  // 添加取消订阅，防止悬空指针
    };
}

#endif