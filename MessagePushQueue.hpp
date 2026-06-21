#pragma once
#ifndef MESSAGEPUSHQUEUE_HPP
#define MESSAGEPUSHQUEUE_HPP

#include <coroutine>
#include <memory>
#include <mutex>

#include "ThreadSafeList.hpp"

namespace TJW
{
    template<typename T>
    class MessagePushQueue
    {
    public:
        class AwaiterBase
        {
        public:
            friend class MessagePushQueue<T>;
            AwaiterBase() = default;

            AwaiterBase(const AwaiterBase&) = delete;
            AwaiterBase(AwaiterBase&&) = delete;
            AwaiterBase& operator=(const AwaiterBase&) = delete;
            AwaiterBase& operator=(AwaiterBase&&) = delete;

            virtual ~AwaiterBase() = default;

            virtual bool await_ready() const noexcept = 0;
            virtual void await_suspend(std::coroutine_handle<> _handle) = 0;
            virtual std::shared_ptr<T> await_resume() noexcept = 0;
        private:
            virtual void setValue(std::shared_ptr<T> _value) = 0;
            virtual void setCoord(const ThreadSafeList<AwaiterBase*>::Coord& _coord) = 0;
            virtual ThreadSafeList<AwaiterBase*>::Coord getCoord() = 0;
        };

        template<typename scheduler_type>
        class Awaiter:public AwaiterBase
        {
        private:
            std::shared_ptr<T> value;
            bool isReady = false;
            std::mutex m;

            MessagePushQueue& messagePushQueue;
            scheduler_type& scheduler;
            ThreadSafeList<AwaiterBase*>::Coord coord;

            std::coroutine_handle<> handle;

            void setValue(std::shared_ptr<T> _value) override;
            void setCoord(const ThreadSafeList<AwaiterBase*>::Coord& _coord) override;
            ThreadSafeList<AwaiterBase*>::Coord getCoord() override;
        public:
            friend class MessagePushQueue<T>;

            Awaiter(MessagePushQueue& _messagePushQueue, scheduler_type& _scheduler);
            virtual ~Awaiter();

            // 删除移动
            Awaiter(Awaiter&&) = delete;
            Awaiter& operator=(Awaiter&&) = delete;

            // 删除拷贝
            Awaiter(const Awaiter&) = delete;
            Awaiter& operator=(const Awaiter&) = delete;

            bool await_ready() const noexcept override;
            void await_suspend(std::coroutine_handle<> _handle) override;
            std::shared_ptr<T> await_resume() noexcept override;
        };

        void push(T value);
        void trigger();

        // 需要指定调度器类型
        template<typename scheduler_type>
        Awaiter<scheduler_type> getAwaiter(scheduler_type& scheduler);

    private:
        ThreadSafeList<AwaiterBase*> awaiterQueue;
        ThreadSafeList<T> dataQueue;

        void subscribe(AwaiterBase* awaiter);
        void unsubscribe(AwaiterBase* awaiter);  // 添加取消订阅，防止悬空指针
    };

    template<typename T>
    template<typename scheduler_type>
    void MessagePushQueue<T>::Awaiter<scheduler_type>::setValue(std::shared_ptr<T> _value)
    {
        {
            std::scoped_lock lock(m);
            value = std::move(_value);
            isReady = true;
        }
        scheduler.push(handle);
    }

    template<typename T>
    template<typename scheduler_type>
    void MessagePushQueue<T>::Awaiter<scheduler_type>::setCoord(const ThreadSafeList<AwaiterBase*>::Coord& _coord)
    {
        std::scoped_lock lock(m);
        coord = _coord;
    }

    template<typename T>
    template<typename scheduler_type>
    inline ThreadSafeList<typename MessagePushQueue<T>::AwaiterBase*>::Coord MessagePushQueue<T>::Awaiter<scheduler_type>::getCoord()
    {
        return coord;
    }

    template<typename T>
    template<typename scheduler_type>
    inline MessagePushQueue<T>::Awaiter<scheduler_type>::Awaiter(MessagePushQueue& _messagePushQueue, scheduler_type& _scheduler)
        :messagePushQueue(_messagePushQueue),
        scheduler(_scheduler),
        isReady(false)
    {

    }

    template<typename T>
    template<typename scheduler_type>
    inline MessagePushQueue<T>::Awaiter<scheduler_type>::~Awaiter()
    {
        if(!coord.expired())
        {
            messagePushQueue.unsubscribe(this);
        }
    }

    template<typename T>
    template<typename scheduler_type>
    inline bool MessagePushQueue<T>::Awaiter<scheduler_type>::await_ready() const noexcept
    {
        std::scoped_lock lock(m);
        return isReady;
    }

    template<typename T>
    template<typename scheduler_type>
    inline void MessagePushQueue<T>::Awaiter<scheduler_type>::await_suspend(std::coroutine_handle<> _handle)
    {
        {
            std::scoped_lock lock(m);
            handle = _handle;
        }
        messagePushQueue.subscribe(this);
    }

    template<typename T>
    template<typename scheduler_type>
    inline std::shared_ptr<T> MessagePushQueue<T>::Awaiter<scheduler_type>::await_resume() noexcept
    {
        std::scoped_lock lock(m);
        return value;
    }

    template<typename T>
    template<typename scheduler_type>
    inline MessagePushQueue<T>::Awaiter<scheduler_type> MessagePushQueue<T>::getAwaiter(scheduler_type& scheduler)
    {
        return Awaiter<scheduler_type>(*this, scheduler);
    }

    template<typename T>
    inline void MessagePushQueue<T>::push(T value)
    {
        std::shared_ptr<AwaiterBase*> awaiter = awaiterQueue.pop_front();
        if (awaiter)
        {
            (*awaiter)->setValue(std::make_shared<T>(value));
        }
        else
        {
            dataQueue.push_back(value);
        }
    }

    template<typename T>
    void MessagePushQueue<T>::trigger()
    {
        while (true)
        {
            std::shared_ptr<AwaiterBase*> awaiter = awaiterQueue.pop_front();
            if (!awaiter) break;


            std::shared_ptr<T> data = dataQueue.pop_front();
            if (data)
            {
                (*awaiter)->setValue(data);
            }
            else
            {
                auto node = awaiterQueue.makeNode(*awaiter);
                auto coord = awaiterQueue.getCoord(node);
                (*awaiter)->setCoord(coord);
                awaiterQueue.push_back(node);
                break;
            }
        }
    }

    template<typename T>
    inline void MessagePushQueue<T>::subscribe(AwaiterBase* awaiter)
    {
        std::shared_ptr<T> data = dataQueue.pop_front();

        if (data)
        {
            awaiter->setValue(data);
        }
        else
        {
            auto node = awaiterQueue.makeNode(awaiter);
            auto coord = awaiterQueue.getCoord(node);
            awaiter->setCoord(coord);

            awaiterQueue.push_back(node);
        }
    }

    template<typename T>
    inline void MessagePushQueue<T>::unsubscribe(AwaiterBase* awaiter)
    {
        awaiterQueue.erase(awaiter->getCoord());
    }
}

#endif