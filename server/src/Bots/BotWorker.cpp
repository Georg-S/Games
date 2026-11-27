#include "Bots/BotWorker.hpp"

#include "GameCore/GameCatalog.hpp"

BotWorker::BotWorker(size_t threadCount)
	: m_threadCount(threadCount > 0 ? threadCount : 1)
{
}

BotWorker::~BotWorker()
{
	stop();
}

void BotWorker::start()
{
	if (m_running.exchange(true))
		return;

	m_threads.reserve(m_threadCount);
	for (size_t i = 0; i < m_threadCount; ++i)
		m_threads.emplace_back(&BotWorker::workerLoop, this);
}

void BotWorker::stop()
{
	if (!m_running.exchange(false))
		return;

	m_jobCv.notify_all();
	for (auto& t : m_threads)
	{
		if (t.joinable())
			t.join();
	}
	m_threads.clear();

	{
		std::lock_guard<std::mutex> lock(m_jobMutex);
		m_jobs.clear();
	}
}

void BotWorker::enqueue(BotJob job)
{
	{
		std::lock_guard<std::mutex> lock(m_jobMutex);
		m_jobs.push_back(std::move(job));
	}
	m_jobCv.notify_one();
}

std::vector<BotResult> BotWorker::pollResults()
{
	std::vector<BotResult> out;
	{
		std::lock_guard<std::mutex> lock(m_resultMutex);
		out.swap(m_results);
	}

	return out;
}

void BotWorker::workerLoop()
{
	while (true)
	{
		BotJob job;
		{
			std::unique_lock<std::mutex> lock(m_jobMutex);
			m_jobCv.wait(lock, [this]()
			{
				return !m_running.load() || !m_jobs.empty();
			});

			if (!m_running.load() && m_jobs.empty())
				return;

			job = std::move(m_jobs.front());
			m_jobs.pop_front();
		}

		if (!job.snapshot)
			continue;

		std::vector<uint8_t> actionData;
		if (auto ai = GameCore::GameCatalog::instance().createAi(job.modeId, static_cast<int>(job.difficulty)))
			actionData = ai->chooseAction(*job.snapshot, job.aiSeat);

		if (actionData.empty())
			continue;

		{
			std::lock_guard<std::mutex> lock(m_resultMutex);
			m_results.push_back(BotResult{
				job.roomId,
				job.generation,
				job.aiSeat,
				std::move(actionData)
			});
		}
	}
}
