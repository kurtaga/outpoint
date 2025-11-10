#pragma once
#include "core/ThreadQueue.hpp"
#include "core/ThreadPool.hpp"

namespace core {

    template<typename T>
    struct TaskState
    {
        // Continuation is what to do next after this task finishes.
        // It is a callback function that runs after the task is done.
        // Usually to process the result or update the state with the result.
        // If the task returns a value (T), the continuation takes that value as its argument.
        // If the task returns void, the continuation just takes no arguments.
        using Continuation = std::conditional_t<
            std::is_void_v<T>,
            std::function<void()>,
            std::function<void(T)>
        >;

        Continuation onComplete;
        std::function<void(std::exception_ptr)> onError;
    };

    template<typename T>
    class Task
    {
    public:
        explicit Task(std::shared_ptr<TaskState<T>> state)
            : state_(std::move(state))
        {
        }

        // Register the main thread continuation to run after
        // the task has completed.
        // TODO: for some reassong here if you put type of Continuation
        // in template instead of F, it goes through "type-erasure twice) 
        // and it forces the caller to already match the Continuation type?
        template<typename F>
        Task& onComplete(F&& f)
        {
            state_->onComplete = std::forward<F>(f);

            return *this;
        }

        template<typename F>
        void onError(F&& f)
        {
            state_->onError = std::forward<F>(f);
        }

        // Take ownership of the stored continuation.
        // Moves the continuation out of the Task, leaving it empty.
        // This ensures the callback can only be executed once,
        // since std::function is move-only in this case.
        // Used by TaskScheduler when dispatching the callback
        // to the main thread, so the Task itself doesn't keep a copy.
        /*TaskState<T>::Continuation takeContinuation()
        {
            return std::move(state_->continuation);
        }*/

    private:
        std::shared_ptr<TaskState<T>> state_;
    };

    class TaskScheduler
    {
    public:
        explicit TaskScheduler(ThreadPool& threadPool)
            : threadPool_(threadPool)
        {
        }

        template<typename F, typename... Args>
        auto run(F&& func, Args&&... args)
        {
            // Deduce the return type of the function (can be void or any value type)
            using ResultType = std::invoke_result_t<F, Args...>;

            // Each task has a shared state that stores its continuation callback
            auto taskState = std::make_shared<TaskState<ResultType>>();
            Task<ResultType> task{ taskState };

            // Push work onto the thread pool for execution
            threadPool_.enqueue(
                [func = std::forward<F>(func),
                tup = std::make_tuple(std::forward<Args>(args)...),
                taskState, &mainThreadQueue = mainThreadQueue_]() mutable
                {
                    try
                    {
                        // Check if function returns void or a value
                        if constexpr (std::is_void_v<ResultType>)
                        {
                            // Returns void

                            // Execute the function with its arguments
                            std::apply(func, tup);

                            // If a continuation was registered, schedule it back on main thread
                            if (taskState->onComplete) // checks if it exists
                            {
                                mainThreadQueue.enqueue(
                                    [continuation = std::move(taskState->onComplete)]() mutable
                                    {
                                        continuation(); // no args because result is void
                                    }
                                );
                            }
                        }
                        else
                        {
                            // Returns a value

                            // Execute the function and capture its return value
                            ResultType result = std::apply(func, tup);

                            // If a continuation was registered, schedule it back on main thread
                            if (taskState->onComplete)
                            {
                                mainThreadQueue.enqueue(
                                    [continuation = std::move(taskState->onComplete),
                                    value = std::move(result)]() mutable
                                    {
                                        continuation(std::move(value)); // pass result to continuation
                                    }
                                );
                            }
                        }
                    }
                    // TODO: ChatGpt did this part, understand and redo it
                    catch (...)
                    {
                        std::exception_ptr exception = std::current_exception();
                        
                        if (taskState->onError)
                        {
                            mainThreadQueue.enqueue(
                                [errorCallback = std::move(taskState->onError), exception]() mutable
                                {
                                    errorCallback(exception);
                                }
                            );
                        }
                        else
                        {
                            mainThreadQueue.enqueue(
                                [exception]()
                                {
                                    try
                                    {
                                        if (exception)
                                        {
                                            std::rethrow_exception(exception);
                                        }
                                    }
                                    catch (const std::exception& e)
                                    {
                                        std::cerr << "Unhandled exception in TaskScheduler: " << e.what() << std::endl;
                                    }
                                    catch (...)
                                    {
                                        std::cerr << "Unhandled unknown exception in TaskScheduler." << std::endl;
                                    }
                                }
                            );
                        }
						
                    }
                }
            );

            return task;
        }
        
        // TODO: consume exceptions

        void pollTasks() { mainThreadQueue_.process(); }

        ThreadPool& threadPool() { return threadPool_; }

    private:
        ThreadQueue mainThreadQueue_; // let it own it's own queue
        ThreadPool& threadPool_;
    };
}
