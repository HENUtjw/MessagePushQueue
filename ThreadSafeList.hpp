#pragma once
#ifndef THREADSAFELIST_HPP
#define THREADSAFELIST_HPP

#include <memory>
#include <mutex>
#include <atomic>
#include <optional>

namespace TJW
{
	template<typename T>
	class ThreadSafeList
	{
	private:
		//双向链表节点
		struct Node
		{
			std::mutex m;
			std::shared_ptr<T> data;
			std::shared_ptr<Node> next;
			std::weak_ptr<Node> prev;
		};
	public:
		//坐标对象，一个节点的句柄
		class Coord
		{
		private:
			std::weak_ptr<Node> node;
			friend ThreadSafeList<T>;
		};

		//插入操作
		std::optional<Coord> insert(Coord, T data); //在coord的后面插入
		Coord push_front(T data);
		Coord push_back(T data);

		//删除操作
		void erase(Coord);
		std::shared_ptr<T>  pop_front();
		std::shared_ptr<T> pop_back();

		ThreadSafeList();
	private:
		std::shared_ptr<Node> head;
		std::shared_ptr<Node> tail;
		std::mutex head_m;
		std::mutex tail_m;

		std::shared_ptr<Node> insert_back(std::shared_ptr<Node> cur, T data);
		std::shared_ptr<Node> insert_front(std::shared_ptr<Node> cur, T data);
		void insert_between(
			std::shared_ptr<Node> prev,
			std::shared_ptr<Node> next,
			std::shared_ptr<Node> new_node
		);//不加锁
	};

	template<typename T>
	ThreadSafeList<T>::ThreadSafeList()
		:head(std::make_shared<Node>()),tail(std::make_shared<Node>())
	{
		head->next = tail;
		tial->prev = head;
	}

	template<typename T>
	std::shared_ptr<typename ThreadSafeList<T>::Node> 
		ThreadSafeList<T>::insert_back(std::shared_ptr<Node> cur, T data)
	{
		if (!cur){ return std::shared_ptr<Node>(); }

		//创建新节点
		auto new_data = std::make_shared<T>(std::move(data));
		auto new_node = std::make_shared<Node>();
		new_node->data = new_data;

		//按顺序加锁
		std::scoped_lock cur_lock(cur->m);
		auto next = cur->next;
		std::scoped_lock next_lock(next->m);

		insert_between(cur, next, new_node);

		return new_node;
	}
	template<typename T>
	std::shared_ptr<typename ThreadSafeList<T>::Node> 
		ThreadSafeList<T>::insert_front(std::shared_ptr<Node> cur, T data)
	{
		if (!cur){ return std::shared_ptr<Node>(); }

		//创建新节点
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
			std::scoped_lock prev_lock(next->m);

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
}

#endif