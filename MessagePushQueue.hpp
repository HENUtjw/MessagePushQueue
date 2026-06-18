#pragma once
#ifndef MESSAGEPUSHQUEUE_HPP
#define MESSAGEPUSHQUEUE_HPP

#include "DefaultQueue.hpp"
#include <coroutine>

namespace TJW
{
	template<typename T>
	class MessagePushQueue
	{
	public:
		class Awaiter
		{
		private:
			std::shared_ptr<T> value;
			bool isReady = false;
			MessagePushQueue& messagePushQueue;
			std::coroutine_handle<> handle;
			mutable std::mutex m;

			void setValue(std::shared_ptr<T> _value);
		public:
			friend class MessagePushQueue<T>;

			Awaiter(MessagePushQueue& _messagePushQueue);

			bool await_ready() const noexcept;
			void await_suspend(std::coroutine_handle<> _handle) noexcept;
			void await_resume() noexcept;
		};

		void push(T value);
		Awaiter getAwaiter() const;

	private:
		ThreadSafeQueue<Awaiter*> awaterQueue;
		ThreadSafeQueue<T> dataQueue;

		void subscribe(Awaiter* awaiter);
	};

	template<typename T>
	inline void MessagePushQueue<T>::Awaiter::setValue(std::shared_ptr<T> _value)
	{
		std::lock_guard lock(m);
		value = _value;
		isReady = true;
	}

	template<typename T>
	inline MessagePushQueue<T>::Awaiter::Awaiter(MessagePushQueue& _messagePushQueue)
		:messagePushQueue(_messagePushQueue),isReady(false)
	{

	}

	template<typename T>
	inline bool MessagePushQueue<T>::Awaiter::await_ready() const noexcept
	{
		return isReady;
	}

	template<typename T>
	inline void MessagePushQueue<T>::Awaiter::await_suspend(std::coroutine_handle<> _handle) noexcept
	{
		handle = _handle;
		messagePushQueue.subscribe(this);
	}


}

#endif // !MESSAGEPUSHQUEUE_HPP
