#pragma once
#ifndef THREADSAFELIST_HPP
#define THREADSAFELIST_HPP

#include <memory>
#include <mutex>
#include <atomic>
#include <optional>
#include <cassert>

namespace TJW
{
	template<typename T>
	class ThreadSafeList
	{
	private:
		//Doubly linked list node
		struct Node
		{
			std::mutex m;
			std::shared_ptr<T> data;
			std::shared_ptr<Node> next;
			std::weak_ptr<Node> prev;
		};
	public:
		//Coordinate object, a handle to a node
		class Coord
		{
		private:
			std::weak_ptr<Node> node;
			friend ThreadSafeList<T>;
		public:
			Coord(std::weak_ptr<Node> _node):node(_node){}
			Coord() = default;

			bool expired() { return node.expired(); }
		};

		//insert operator
		std::optional<Coord> insert(Coord coord,const T& data); //Insert after coord
		Coord push_front(const T& data);
		Coord push_back(const T& data);

		//remove operator
		void erase(Coord);
		std::shared_ptr<T>  pop_front();
		std::shared_ptr<T> pop_back();

		ThreadSafeList();
	private:
		const std::shared_ptr<Node> head;
		const std::shared_ptr<Node> tail;

		std::shared_ptr<Node> insert_back(std::shared_ptr<Node> cur, T data);
		std::shared_ptr<Node> insert_front(std::shared_ptr<Node> cur, T data);
		void insert_between(
			std::shared_ptr<Node> prev,
			std::shared_ptr<Node> next,
			std::shared_ptr<Node> new_node
		);//No lock

		std::shared_ptr<T> erase(std::shared_ptr<Node> cur);
		void erase(
			std::shared_ptr<Node> prev, 
			std::shared_ptr<Node> next, 
			std::shared_ptr<Node> back
		);//No lock
	};

	template<typename T>
	std::optional<typename ThreadSafeList<T>::Coord> ThreadSafeList<T>::insert(Coord coord,const T& data)
	{
		std::shared_ptr<Node> cur_node = coord.node.lock();
		auto res = insert_back(cur_node, data);
		if (!res){return std::nullopt;}
		return Coord(res);
	}

	template<typename T>
	typename ThreadSafeList<T>::Coord ThreadSafeList<T>::push_front(const T& data)
	{
		auto res = insert_back(head, data);
		return Coord(res);
	}

	template<typename T>
	typename ThreadSafeList<T>::Coord ThreadSafeList<T>::push_back(const T& data)
	{
		auto res = insert_front(tail, data);
		return Coord(res);
	}

	template<typename T>
	void ThreadSafeList<T>::erase(Coord coord)
	{
		std::shared_ptr<Node> cur_node = coord.node.lock();
		erase(cur_node);
	}

	template<typename T>
	std::shared_ptr<T> ThreadSafeList<T>::pop_front()
	{
		std::scoped_lock head_lock(head->m);
		auto front = head->next;
		if (front == tail) { return std::shared_ptr<T>(); }

		std::scoped_lock front_lock(front->m);
		auto back = front->next;
		assert(back);

		std::scoped_lock back_lock(back->m);
		erase(head, front, back);

		return front->data;
	}

	template<typename T>
	inline std::shared_ptr<T> ThreadSafeList<T>::pop_back()
	{
		std::shared_ptr<Node> back;
		std::shared_ptr<T> data;
		do {
			{
				std::scoped_lock tail_lock(tail->m);
				back = tail->prev.lock();
			}
			if (back == head) { return std::shared_ptr<T>(); }
		} while (!(data = erase(back)));
		return data;
	}

	template<typename T>
	ThreadSafeList<T>::ThreadSafeList()
		:head(std::make_shared<Node>()),tail(std::make_shared<Node>())
	{
		head->next = tail;
		tail->prev = head;
	}

	template<typename T>
	std::shared_ptr<typename ThreadSafeList<T>::Node> 
		ThreadSafeList<T>::insert_back(std::shared_ptr<Node> cur, T data)
	{
		if (!cur){ return std::shared_ptr<Node>(); }

		//Create a new node
		auto new_data = std::make_shared<T>(std::move(data));
		auto new_node = std::make_shared<Node>();
		new_node->data = new_data;

		//Lock in sequence
		std::scoped_lock cur_lock(cur->m);
		auto next = cur->next;
		if (!next) { return std::shared_ptr<Node>(); }
		std::scoped_lock next_lock(next->m);

		insert_between(cur, next, new_node);

		return new_node;
	}

	template<typename T>
	std::shared_ptr<typename ThreadSafeList<T>::Node> 
		ThreadSafeList<T>::insert_front(std::shared_ptr<Node> cur, T data)
	{
		if (!cur){ return std::shared_ptr<Node>(); }

		//Create a new node
		auto new_data = std::make_shared<T>(std::move(data));
		auto new_node = std::make_shared<Node>();
		new_node->data = new_data;

		while(true)
		{
			std::shared_ptr<Node> prev;
			{
				std::scoped_lock cur_lock(cur->m);
				prev = cur->prev.lock();
			}
			if (!prev) { return std::shared_ptr<Node>(); }

			std::scoped_lock prev_lock(prev->m);
			auto next = prev->next;
			if (!next || next!=cur) { continue; }
			std::scoped_lock next_lock(next->m);

			insert_between(prev, next, new_node);
			break;
		}
		return new_node;
	}

	template<typename T>
	inline void ThreadSafeList<T>::insert_between(
		std::shared_ptr<Node> prev, 
		std::shared_ptr<Node> next, 
		std::shared_ptr<Node> new_node)
	{
		new_node->next = next;
		prev->next = new_node;
		new_node->prev = prev;
		next->prev = new_node;
	}

	template<typename T>
	std::shared_ptr<T> ThreadSafeList<T>::erase(std::shared_ptr<Node> cur)
	{
		if (!cur) { return std::shared_ptr<T>(); }

		while (true)
		{
			std::shared_ptr<Node> prev;
			{
				std::scoped_lock cur_lock(cur->m);
				prev = cur->prev.lock();
			}
			if (!prev) { return std::shared_ptr<T>(); }

			std::scoped_lock prev_lock(prev->m);
			auto next = prev->next;
			if (!next || next != cur) { continue; }

			std::scoped_lock next_lock(next->m);
			auto back = next->next;
			assert(back);
			
			std::scoped_lock back_lock(back->m);
			erase(prev, next, back);
			return next->data;
		}
	}
	template<typename T>
	inline void ThreadSafeList<T>::erase(
		std::shared_ptr<Node> prev, 
		std::shared_ptr<Node> next, 
		std::shared_ptr<Node> back)
	{
		next->prev = std::weak_ptr<Node>();
		next->next = std::shared_ptr<Node>();
		prev->next = back;
		back->prev = prev;
	}
}

#endif