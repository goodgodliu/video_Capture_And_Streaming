#ifndef FFThreadPool_H
#define FFThreadPool_H

#include <vector>
#include <thread>
#include <queue>
#include <mutex>
#include <condition_variable>
#include <functional>
#include<atomic>

/**
 * @brief FFThreadPool 线程池类
 * @details 实现一个简单的线程池，支持提交无参/带参的成员函数任务、普通函数任务，
 *          支持初始化线程数、停止所有线程、等待线程结束等操作
 */
class FFThreadPool {
public:
    explicit FFThreadPool();
    ~FFThreadPool();

    void init(size_t threadCount_);
    void stop();
    void wait();

    /**
     * @brief 提交普通函数/可调用对象任务
     * @tparam Func 可调用对象类型（函数、lambda、函数对象等）
     * @param func 无参数的可调用对象，返回值会被忽略
     */
    template<typename Func>
    void submit(Func func){
        std::function<void()> task = func; // 把 lambda 转成 std::function
        //enqueueTask(func);
        enqueueTask(task);
    }

//    /**
//     * @brief 提交无参数的类成员函数到线程池（自动释放对象）把一个 类的成员函数 提交给线程池执行，执行完自动把对象删掉！
//     * @tparam Class 类类型
//     * @tparam Func 类成员函数类型（无参数、无返回值）
//     * @param obj 类对象指针，线程池执行完任务后会自动 delete 该对象
//     * @param memberFunc 类成员函数指针，格式为 &Class::FuncName
//     * @note 对象由线程池接管生命周期，外部不可再释放
//     * @example
//     * ```cpp
//     * class Test { public: void run() {} };
//     * pool.submit(new Test(), &Test::run);
//     * ```
//     */
//    template<typename Class,typename Func>
//    void submit(Class* obj,Func memberFunc){
//        std::function<void()> task = [obj,memberFunc](){
//            (obj->*memberFunc)();
//            delete obj;
//        };
//        enqueueTask(task);
//    }

//    /**
//     * @brief 提交带参数的类成员函数到线程池（自动释放对象）
//     * @tparam Class 类类型
//     * @tparam Func 类成员函数类型
//     * @tparam Args 成员函数参数类型包
//     * @param obj 类对象指针，线程池执行完任务后会自动 delete 该对象
//     * @param memberFunc 类成员函数指针，格式为 &Class::FuncName
//     * @param args 成员函数的参数（支持右值引用、左值引用）
//     * @note 1. 参数会被完美转发到成员函数；
//     *       2. 对象由线程池接管生命周期，外部不可再释放；
//     *       3. 支持任意数量、任意类型的参数（需与成员函数签名匹配）
//     * @example
//     * ```cpp
//     * class Test { public: void run(int a, std::string b) {} };
//     * pool.submit(new Test(), &Test::run, 10, "hello");
//     * ```
//     */
//    template<typename Class,typename Func,typename... Args>
//    void submit(Class*obj,Func memberFunc, Args&&... args){
//        std::function<void()> task =  [obj, memberFunc, args...]() mutable {
//            (obj->*memberFunc)(std::forward<Args>(args)...);
//            delete obj;
//        };
//        enqueueTask(task);
//    }

private:
    void work();
    std::function<void()> getTask();
    void enqueueTask(std::function<void()>task);

private:
    std::vector<std::thread> threadVec;       // 存储工作线程的容器
    std::queue<std::function<void()>> taskQueue; // 任务队列，存储待执行的任务
    std::mutex mutex;                         // 保护任务队列和停止标志的互斥锁
    std::condition_variable cond;             // 用于线程间同步的条件变量
    bool m_stop;                              // 线程池停止标志
    size_t threadCount;                       // 工作线程数量

};
#endif // FFFFThreadPool_H
