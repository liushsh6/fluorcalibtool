#include "Logger.h"

#ifdef Q_WS_WIN
#include <windows.h>
#else
#include <sys/stat.h>
#include <sys/types.h>
#include <utime.h>
#endif

const char* Logger::NEW_LINE = "\n";
const char* Logger::FILE_NAME_FORMAT = "%04d%02d%02d_%02d%02d%02d.log";
const char* Logger::NOW_FILE_NAME = "now.log";

std::size_t fileByteSize(const char* fileName) {
  if (fileName == nullptr) {
    return 0;
  }

  struct stat fStat;
  if (stat(fileName, &fStat)) {
    return 0;
  }
  return fStat.st_size;
}

Logger::Logger()
    : mLogFile{nullptr},
      mLogLineNum{0},
      mFirstBoot{true},
      mMaxLineSize{3000},
      mMaxStgSize{2 * 1024 * 1024}, /** 2M, about 13500 line **/
      mMaxLogNum{5} {
  if (fileByteSize(NOW_FILE_NAME) >= mMaxStgSize) {
    resetFileName(mFileName, FILE_NAME_SIZE);
    rename(NOW_FILE_NAME, mFileName);
    // printf("Adjust Logger. %s ==> %s\n", NOW_FILE_NAME, mFileName);
    adjustLog();
  }
}

Logger::~Logger() {
  if (nullptr != mLogFile) {
    fclose(mLogFile);
    mLogFile = nullptr;
  }
}

void Logger::operator()(QtMsgType, const QMessageLogContext& context,
                        const QString& msg) {
  Q_UNUSED(context)

  mMutex.lock();

  if (NULL == mLogFile) {
    mLogFile = fopen(NOW_FILE_NAME, "a");
  }

  time(&mCurrTime);
  localtime_r(&mCurrTime, &mTmInf);

  struct timeval tv;
  struct timezone tz;
  gettimeofday(&tv, &tz);

  if ((fprintf(mLogFile, "[%02d:%02d:%02d.%03ld]", mTmInf.tm_hour,
               mTmInf.tm_min, mTmInf.tm_sec, tv.tv_usec / 1000) < 0) ||
      (fputs(msg.toUtf8(), mLogFile) < 0) || (fputs(NEW_LINE, mLogFile) < 0) ||
      fflush(mLogFile) || (++mLogLineNum >= mMaxLineSize)) {
    fclose(mLogFile);
    adjustLog();

    resetFileName(mFileName, FILE_NAME_SIZE);
    rename(NOW_FILE_NAME, mFileName);

    mLogFile = fopen(NOW_FILE_NAME, "a");
    mLogLineNum = 0;
  } else if (0 == (mLogLineNum % REOPEN_LINE_SIZE)) {
    fclose(mLogFile);
    mLogFile = fopen(NOW_FILE_NAME, "a");
    fprintf(mLogFile, "[Date:%04d-%02d-%02d]\n", mTmInf.tm_year + 1900,
            mTmInf.tm_mon + 1, mTmInf.tm_mday);
  }
  mMutex.unlock();
}

uint Logger::maxLogNum() const { return mMaxLogNum; }

void Logger::setMaxLogNum(uint maxLogSize) { mMaxLogNum = maxLogSize; }

uint Logger::maxStgSize() const { return mMaxStgSize; }

void Logger::setMaxStgSize(uint maxStgSize) { mMaxStgSize = maxStgSize; }

uint Logger::maxLineSize() const { return mMaxLineSize; }

void Logger::setMaxLineSize(uint maxLineSize) { mMaxLineSize = maxLineSize; }

void Logger::resetFileName(char* fileName, std::size_t size) {
  memset(fileName, 0x0, FILE_NAME_SIZE);
  time_t currTime;
  time(&currTime);

  struct tm tmInf;
  localtime_r(&currTime, &tmInf);

  snprintf(fileName, size, Logger::FILE_NAME_FORMAT, tmInf.tm_year + 1900,
           tmInf.tm_mon + 1, tmInf.tm_mday, tmInf.tm_hour, tmInf.tm_min,
           tmInf.tm_sec);
}

void Logger::adjustLog() {
  QTime time;
  time.start();
  std::vector<std::string> fileNameVec;
  if (scanDir(".", fileNameVec)) {
    std::vector<std::string> logVec;
    findLog(fileNameVec, logVec);
    sort(logVec.begin(), logVec.end());
    if (resize(logVec, logVec.size() - mMaxLogNum + 1, true)) {
      rm(logVec);
    }
  }
}

bool Logger::scanDir(const char* dirPath, std::vector<std::string>& fileNameVec,
                     unsigned char direntType) {
  struct dirent** entryList;
  int count = scandir(dirPath, &entryList, 0, alphasort);
  if (count < 0) {
    printf("scanDir error!");
    return false;
  }
  std::vector<std::string> logNameVec;
  for (int entryIndex = 0; entryIndex < count; ++entryIndex) {
    struct dirent* entry = NULL;
    entry = entryList[entryIndex];
    if (NULL != entry) {
      if (direntType == entry->d_type) {
        fileNameVec.push_back(entry->d_name);
      }
      free(entry);
    }
  }
  free(entryList);
  return true;
}

bool Logger::findLog(const std::vector<std::string>& vec,
                     std::vector<std::string>& logVec) {
  const static std::size_t LOG_NAME_SIZE = 19;
  for (std::vector<std::string>::const_iterator itr = vec.begin();
       vec.end() != itr; ++itr) {
    const std::string& fileName = *itr;
    if (LOG_NAME_SIZE == fileName.length() && (8 == fileName.find("_")) &&
        (15 == fileName.find(".log"))) {
      logVec.push_back(fileName);
    }
  }
  return true;
}

bool Logger::resize(std::vector<std::string>& vec, int keepSize,
                    bool isSaveHead) {
  if ((vec.size() <= 0) || (keepSize <= 0)) {
    return false;
  }

  long long eraseSize = vec.size();
  eraseSize -= keepSize;
  if (eraseSize <= 0) {
    return false;
  }

  if (isSaveHead) {
    std::vector<std::string>::iterator end = vec.end();
    vec.erase(end - eraseSize, end);
  } else {
    std::vector<std::string>::iterator begin = vec.begin();
    vec.erase(begin, begin + eraseSize);
  }
  return true;
}

void Logger::rm(const std::vector<std::string>& vec) {
  for (std::size_t fileIndex = 0; fileIndex < vec.size(); ++fileIndex) {
    unlink(vec[fileIndex].c_str());
  }
}
