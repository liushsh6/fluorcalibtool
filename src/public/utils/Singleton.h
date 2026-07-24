#ifndef SINGLETON_H
#define SINGLETON_H
#include "MacrosLog.h"

template <typename T>
class Singleton {
 public:
  static T& instance() {
    // static T inst;
    // return inst;
    static T* inst = new T();
    return *inst;
  }

  /**
  static T* instanceA(){
      static T* pInst = NULL;
      if (NULL == pInst)
      {
          static QMutex mutex;
          mutex.lock();
          if (NULL == pInst)
          {
              pInst = new T;
          }
          mutex.unlock();
      }
      return pInst;
  }
  */
 private:
  Singleton(const Singleton&);            /* 保证外部不能创建实例 */
  Singleton& operator=(const Singleton&); /* 保证不能通过赋值操作创建实例 */
 protected:
  Singleton() {
    // LOG_INFO << "Singleton instance. [this:" << this << "]";
  } /* protected确保子类可以创建对象 */
  virtual ~Singleton() {} /* 确保子类析构可以调用派生类析构函数 */
};

#endif  // SINGLETON_H
