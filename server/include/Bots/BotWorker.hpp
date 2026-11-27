#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include "GameCore/IGame.hpp"

/// Background AI computation request for a single room turn.
struct BotJob
{
	uint32_t roomId = 0;
	uint64_t generation = 0;
	GameCore::GameModeId modeId;
	uint8_t difficulty = 0;
	int aiSeat = 0;
	std::unique_ptr<GameCore::IGame> snapshot;
};

/// Completed AI move returned to the server main loop.
struct BotResult
{
	uint32_t roomId = 0;
	uint64_t generation = 0;
	int aiSeat = 0;
	std::vector<uint8_t> actionData;
};

/// Fixed-size thread pool that evaluates IAiPlayer::chooseAction off the server's main loop.
class BotWorker
{
public:
	explicit BotWorker(size_t threadCount = 2);
	~BotWorker();

	BotWorker(const BotWorker&) = delete;
	BotWorker& operator=(const BotWorker&) = delete;

	void start();
	void stop();

	void enqueue(BotJob job);
	std::vector<BotResult> pollResults();

private:
	void workerLoop();

	size_t m_threadCount = 2;
	std::atomic<bool> m_running{ false };
	std::vector<std::thread> m_threads;

	std::mutex m_jobMutex;
	std::condition_variable m_jobCv;
	std::deque<BotJob> m_jobs;

	std::mutex m_resultMutex;
	std::vector<BotResult> m_results;
};
