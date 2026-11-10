#ifndef LOGGER_H
#define LOGGER_H

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMutex>
#include <QString>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "MacrosLog.h"

class Logger {
public:
  Logger();
  virtual ~Logger();

  void operator()(QtMsgType msgType, const char *msg);

  uint maxLineSize() const;
  void setMaxLineSize(uint maxLineSize);

  uint maxStgSize() const;
  void setMaxStgSize(uint maxStgSize);

  uint maxLogNum() const;
  void setMaxLogNum(uint maxLogNum);

  uint reopenLineSize() const;
  void setReopenLineSize(uint reopenLineSize);

private:
  void resetFileName();
  FILE *openLogFile(const QString &path);
  void adjustLog();

  // 兼容原签名：direntType 无意义（Qt 不提供），仅为不破坏接口
  bool scanDir(const char *dirPath, std::vector<std::string> &fileNameVec,
               unsigned char direntType = 0);

  bool findLog(const std::vector<std::string> &vec,
               std::vector<std::string> &logVec);

  void rm(const std::string &dirPath, const std::vector<std::string> &vec);

private:
  FILE *mLogFile;
  // @brief file name
  QString mFileName;

  // @brief line number of logger
  uint mLogLineNum;

  // @brief max line size of a logger file
  uint mMaxLineSize;
  // @brief :max storage size of a logger file
  uint mMaxStgSize;
  // @brief save log size
  uint mMaxLogNum;

  QMutex mMutex;

  // @brief: reopen line size of a logger file
  uint mReopenLineSize;
  // @brief: new line string
  const static std::string NEW_LINE;
  // @brief: file name directory
  const std::string LOG_DIR;
  // @brief: file name now
  const static std::string NOW_FILE_NAME;
};

#endif // LOGGER_H
