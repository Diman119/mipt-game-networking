#pragma once
#include <condition_variable>
#include <queue>

// Source - https://stackoverflow.com/a/52128086
// Posted by Serge Rogatch
// Retrieved 2026-03-12, License - CC BY-SA 4.0

template <typename T>
class blocking_queue
{
	std::condition_variable _cv_can_pop;
	std::mutex _sync;
	std::queue<T> _queue;
	bool _shutting_down = false;

public:
	void Push(const T& item)
	{
		{
			std::unique_lock lock(_sync);
			_queue.push(item);
		}
		_cv_can_pop.notify_one();
	}

	void RequestShutdown()
	{
		{
			std::unique_lock lock(_sync);
			_shutting_down = true;
		}
		_cv_can_pop.notify_all();
	}

	bool Pop(T& item)
	{
		std::unique_lock lock(_sync);
		for (;;)
		{
			if (_queue.empty())
			{
				if (_shutting_down)
				{
					return false;
				}
			}
			else
			{
				break;
			}
			_cv_can_pop.wait(lock);
		}
		item = std::move(_queue.front());
		_queue.pop();
		return true;
	}
};
