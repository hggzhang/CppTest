#pragma once

#include <unordered_map>
#include <string>
#include <memory>
#include <functional>
#include <vector>
#include <list>
#include <typeindex>
#include <typeinfo>
#include "Event.h"
#include "TSingleton.h"

#define ENABLE_EVENTBUS_MULTI_THREAD

#ifdef ENABLE_EVENTBUS_MULTI_THREAD
#include <mutex>
#include <atomic>
#endif

class EventBus;

class EventListenerBase
{
public:
	int ID = 0;
	std::type_index Key = typeid(void);
};

template<typename EventT>
class EventListener : public EventListenerBase
{	
public:
	std::function<void(const EventT&)> callback;
	EventListener( std::function<void(const EventT&)> InCB)
		:callback(std::move(InCB))
	{
		Key = typeid(EventT);
	};
};

class EventBus : public Singleton<EventBus>
{
	friend class Singleton<EventBus>;
private:

#ifdef ENABLE_EVENTBUS_MULTI_THREAD
	mutable std::mutex mutex;
#endif

	// we use type_index as the key to store different event types, they more safe than using typeid(T) as string, 
	// and use weak_ptr to avoid circular reference
	std::unordered_map<std::type_index, std::list<std::weak_ptr<EventListenerBase>>> subers;
public:
	void Sub(std::shared_ptr<EventListenerBase> lsner)
	{
#ifdef ENABLE_EVENTBUS_MULTI_THREAD
		std::lock_guard<std::mutex> lock(mutex);
#endif

		std::type_index typeIndex = lsner->Key;
		if (subers.find(typeIndex) == subers.end())
		{
			subers[typeIndex] = std::list<std::weak_ptr<EventListenerBase>>();
		}

		subers[typeIndex].push_back(lsner);
	}

	void UnSub(std::shared_ptr<EventListenerBase> lsner)
	{
#ifdef ENABLE_EVENTBUS_MULTI_THREAD
		std::lock_guard<std::mutex> lock(mutex);
#endif
		std::type_index typeIndex = lsner->Key;
		auto it = subers.find(typeIndex);
		if (it != subers.end())
		{
			auto& vec = subers[typeIndex];
			// we need to compare the raw pointer, because the shared_ptr in vec is different from lsner
			vec.erase(std::remove_if(vec.begin(), vec.end(), 
				[&](const std::weak_ptr<EventListenerBase>& wp) {
					auto sp = wp.lock();
					return !sp || sp.get() == lsner.get();
				}),
				vec.end());

			if (vec.empty()) {
				subers.erase(it);
			}
		}
	}
	
	template<typename EventT>
	void Pub(const EventT& event)
	{
		// prevent infinite recursion
		static thread_local int depth = 0;
		constexpr int MAX_DEPTH = 10;

		if (depth >= MAX_DEPTH) {
			// log error
			return;
		}

		depth++;
		std::vector<std::shared_ptr<EventListenerBase>> validListeners;

		{
			#ifdef ENABLE_EVENTBUS_MULTI_THREAD
			std::lock_guard<std::mutex> lock(mutex);
			#endif

			// get valid ones and prevent callbacks from modifying the subers map during iteration
			// we cant't put validListeners outside, because Pub might be called recursively

			std::type_index typeIndex = typeid(EventT);
			if (subers.find(typeIndex) != subers.end())
			{
				auto& list = subers[typeIndex];
				for (auto it = list.begin(); it != list.end(); )
				{
					if (auto lsner = it->lock())
					{
						validListeners.push_back(lsner);

						++it;
					}
					else
					{
						it = list.erase(it);
					}
				}
			}
		}

		for (auto& lsner : validListeners) {
			try
			{
				auto derivedLsner = std::static_pointer_cast<EventListener<EventT>>(lsner);
				if (derivedLsner)
				{
					derivedLsner->callback(event);
				}
				else
				{
					// log error
					continue;
				}
			}
			catch (...)
			{
				// log error
				continue;
			}
		}

		depth--;
	}
};

class EventRegister
{
private:
#ifdef ENABLE_EVENTBUS_MULTI_THREAD
	std::atomic<int> id = 0;
#else
	int id = 0;
#endif
public:
	std::vector<std::shared_ptr<EventListenerBase>> listeners;

	template<typename EventT>
	int Sub(std::function<void(const EventT&)> callback)
	{
		auto& bus = EventBus::GetInst();
		auto listener = std::make_shared<EventListener<EventT>>(callback);
		listener->ID = ++id;
		bus.Sub(listener);
		listeners.push_back(std::move(listener));
		return id;
	}

	void UnSub(int ID)
	{
		auto& bus = EventBus::GetInst();
		auto it = std::remove_if(listeners.begin(), listeners.end(),
			[&](const std::shared_ptr<EventListenerBase>& lsner) {
				if (lsner->ID == ID)
				{
					bus.UnSub(lsner);
					return true;
				}
				return false;
			});
		listeners.erase(it, listeners.end());
	}

	void Clear()
	{
		auto& bus = EventBus::GetInst();
		for (auto& lsner : listeners)
		{
			bus.UnSub(lsner);
		}
		listeners.clear();
	}
};