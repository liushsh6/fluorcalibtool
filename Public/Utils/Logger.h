#ifndef LOGGER_H
#define LOGGER_H
#include <dirent.h>
#include <sys/time.h>
#include <unistd.h>

#include <QDebug>
#include <QMutex>
#include <QTime>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

#include "MacrosLog.h"
#include "Singleton.h"

class Logger : public Singleton<Logger> {
  friend class Singleton<Logger>;
  Logger();
  virtual ~Logger();

 public:
  void operator()(QtMsgType msgType, const QMessageLogContext& context,
                  const QString& msg);

  uint maxLineSize() const;
  void setMaxLineSize(uint maxLineSize);

  uint maxStgSize() const;
  void setMaxStgSize(uint maxStgSize);

  uint maxLogNum() const;
  void setMaxLogNum(uint maxLogNum);

 private:
  void resetFileName(char* fileName, std::size_t size);

  void adjustLog();

  void cleanLogFile();

  bool scanDir(const char* dirPath, std::vector<std::string>& fileNameVec,
               unsigned char direntType = DT_REG);

  bool findLog(const std::vector<std::string>& vec,
               std::vector<std::string>& logVec);

  void showFileName(const std::vector<std::string>& vec);

  bool resize(std::vector<std::string>& vec, int keepSize, bool isSaveHead);

  void rm(const std::vector<std::string>& vec);

 private:
  // @brief file name
  const static std::size_t FILE_NAME_SIZE = 32;

  FILE* mLogFile;
  // @brief file name
  char mFileName[FILE_NAME_SIZE];

  // @brief line number of logger
  uint mLogLineNum;
  // @brief first boot flag
  bool mFirstBoot;

  // @brief max line size of a logger file
  uint mMaxLineSize;
  // @brief :max storage size of a logger file
  uint mMaxStgSize;
  // @brief save log size
  uint mMaxLogNum;

  QMutex mMutex;
  time_t mCurrTime;
  struct tm mTmInf;

  // @brief reopen line size of a logger file
  const static uint REOPEN_LINE_SIZE = 50;
  // @brief new line string
  const static char* NEW_LINE;
  // @brief file name format
  const static char* FILE_NAME_FORMAT;
  // @brief file name regex
  const static char* NOW_FILE_NAME;
};

#endif  // GLOBAL_LOGGER_H
