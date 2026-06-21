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
	public:
		//Doubly linked list node
		class Node
		{
		private:
			std::mutex m;
			std::shared_ptr<T> data;
			std::shared_ptr<Node> next;
			std::weak_ptr<Node> prev;
		friend class ThreadSafeList<T>;
		};
		//Coordinate object, a handle to a node
		class Coord
		{
		private:
			std::weak_ptr<Node> node;
			friend class ThreadSafeList<T>;
		public:
			Coord(std::weak_ptr<Node> _node):node(_node){}
			Coord() = default;

			Coord(const Coord&) = default;
			Coord(Coord&&) = default;
			Coord& operator=(const Coord&) = default;
			Coord& operator=(Coord&&) = default;

			bool expired() const { return node.expired(); }
		};

		//insert operator
		std::optional<Coord> insert(Coord coord,const T& data); //Insert after coord
		std::optional<Coord> insert(Coord coord, std::shared_ptr<Node> node);
		Coord push_front(const T& data);
		Coord push_front(std::shared_ptr<Node> node);
		Coord push_back(const T& data);
		Coord push_back(std::shared_ptr<Node> node);

		static std::shared_ptr<Node> makeNode(const T& data);
		static Coord getCoord(std::shared_ptr<Node> node);

		//remove operator
		void erase(Coord);
		std::shared_ptr<T>  pop_front();
		std::shared_ptr<T> pop_back();

		ThreadSafeList();
	private:
		const std::shared_ptr<Node> head;
		const std::shared_ptr<Node> tail;

		std::shared_ptr<Node> insert_back(std::shared_ptr<Node> cur, std::shared_ptr<Node> new_node);
		std::shared_ptr<Node> insert_front(std::shared_ptr<Node> cur, std::shared_ptr<Node> new_node);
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
		std::shared_ptr<Node> new_node = makeNode(data);
		return insert(coord, new_node);
	}

	template<typename T>
	inline std::optional<typename ThreadSafeList<T>::Coord> ThreadSafeList<T>::insert(Coord coord, std::shared_ptr<Node> node)
	{
		std::shared_ptr<Node> cur_node = coord.node.lock();
		auto res = insert_back(cur_node, node);
		if (!res) { return std::nullopt; }
		return Coord(res);
	}

	template<typename T>
	typename ThreadSafeList<T>::Coord ThreadSafeList<T>::push_front(const T& data)
	{
		std::shared_ptr<Node> new_node = makeNode(data);
		return push_front(new_node);
	}

	template<typename T>
	inline ThreadSafeList<T>::Coord ThreadSafeList<T>::push_front(std::shared_ptr<Node> node)
	{
		auto res = insert_back(head, node);
		return Coord(res);
	}

	template<typename T>
	typename ThreadSafeList<T>::Coord ThreadSafeList<T>::push_back(const T& data)
	{
		std::shared_ptr<Node> new_node = makeNode(data);
		return push_back(new_node);
	}

	template<typename T>
	inline ThreadSafeList<T>::Coord ThreadSafeList<T>::push_back(std::shared_ptr<Node> node)
	{
		auto res = insert_front(tail, node);
		return Coord(res);
	}

	template<typename T>
	inline std::shared_ptr<typename ThreadSafeList<T>::Node> ThreadSafeList<T>::makeNode(const T& data)
	{
		auto new_data = std::make_shared<T>(data);
		auto new_node = std::make_shared<Node>();
		new_node->data = new_data;

		return new_node;
	}

	template<typename T>
	inline ThreadSafeList<T>::Coord ThreadSafeList<T>::getCoord(std::shared_ptr<Node> node)
	{
		return Coord(node);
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
		ThreadSafeList<T>::insert_back(std::shared_ptr<Node> cur, std::shared_ptr<Node> new_node)
	{
		if (!cur){ return std::shared_ptr<Node>(); }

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
		ThreadSafeList<T>::insert_front(std::shared_ptr<Node> cur, std::shared_ptr<Node> new_node)
	{
		if (!cur){ return std::shared_ptr<Node>(); }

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