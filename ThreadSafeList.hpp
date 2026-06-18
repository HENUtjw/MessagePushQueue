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
		std::shared_ptr<Node> head_prev;
		std::shared_ptr<Node> tail_next;
		Coord head;
		std::mutex head_m;
		Coord tail;
		std::mutex tail_m;

		std::optional<Coord> insert_back(Coord, T data);
	};

	template<typename T>
	inline ThreadSafeList<T>::ThreadSafeList()
		:head_prev(std::make_shared<Node>()),tail_next(std::make_shared<Node>())
	{
		head_ptev->next = tail_next;
		tial_next->prev = head_prev;
		head.node = 
	}
}

#endif