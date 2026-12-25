#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <thread>
#include <unordered_set>
#include <vector>

class IThreadedFileIO;

// net.minecraft.src.ThreadedFileIOBase
class ThreadedFileIOBase
{
public:
	static ThreadedFileIOBase threadedIOInstance;

	ThreadedFileIOBase(const ThreadedFileIOBase &) = delete;
	ThreadedFileIOBase &operator=(const ThreadedFileIOBase &) = delete;
	~ThreadedFileIOBase();

	void queueIO(IThreadedFileIO *task);
	void waitForFinish();
	void cancelTask(IThreadedFileIO *task);
	// True while a write is queued or running. A game thread that sleeps then
	// hands the CPU to this (normal priority) thread for as long as the write
	// takes, not for the 1 ms it asked for.
	bool isBusy();

private:
	ThreadedFileIOBase();
	void run();
	void processQueue();

	std::vector<IThreadedFileIO *> threadedIOQueue;
	std::unordered_set<IThreadedFileIO *> requeueRequested;
	IThreadedFileIO *activeTask;
	std::mutex queueMutex;
	std::condition_variable queueCondition;
	std::condition_variable finishCondition;
	std::thread worker;
	std::uint64_t writeQueuedCounter;
	std::uint64_t savedIOCounter;
	bool isThreadWaiting;
	bool stopping;
};
