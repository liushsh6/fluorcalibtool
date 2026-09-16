#include "Logger.h"

// #include "Util.h"  // 不再需要 util::fileByteSize，使用 QFileInfo 即可
#include <cstdio>
#include <iostream>
#include <QStandardPaths>

const std::string Logger::NEW_LINE = "\n";
// 仅保留名义上的常量，真正的格式由 QDateTime 生成 "yyyyMMdd_hhmmss"
const std::string Logger::FILE_NAME_FORMAT = "%04d%02d%02d_%02d%02d%02d.log";
const std::string Logger::NOW_FILE_NAME = "now.log";

Logger::Logger()
    : mLogFile{nullptr},
      mLogLineNum{0},
      mFirstBoot{true},
      mMaxLineSize{3000},
      mMaxStgSize{2 * 1024 * 1024}, /** 2M, about 13500 line **/
      mMaxLogNum{5},
      mReopenLineSize{100},
      LOG_DIR{(QStandardPaths::writableLocation(
                   QStandardPaths::AppLocalDataLocation) + "/logs").toStdString()} {
  // 创建 logs 目录（如果不存在）
  QDir().mkpath(QString::fromStdString(LOG_DIR));

  const std::string nowFilePath = LOG_DIR + "/" + NOW_FILE_NAME;

  QFileInfo nowInfo(QString::fromStdString(nowFilePath));
  if (nowInfo.exists() && nowInfo.size() >= static_cast<qint64>(mMaxStgSize)) {
    // 轮转 now.log -> yyyyMMdd_hhmmss.log
    resetFileName();
    QFile::rename(QString::fromStdString(nowFilePath), mFileName);
  }

  adjustLog();
}

Logger::~Logger() {
  if (nullptr != mLogFile) {
    std::fclose(mLogFile);
    mLogFile = nullptr;
  }
}

void Logger::operator()(QtMsgType /*msgType*/, const char* msg) {
  QMutexLocker locker(&mMutex);

  const std::string nowPath = LOG_DIR + "/" + NOW_FILE_NAME;
  if (mLogFile == nullptr) {
    mLogFile = openLogFile(QString::fromStdString(nowPath));
  }

  if (!mLogFile) {
    // Do not use Qt logging here: its handler calls this logger recursively.
    std::fprintf(stderr, "%s\n", msg);
    return;
  }

  const QDateTime dt = QDateTime::currentDateTime();
  const QTime t = dt.time();

  // [hh:mm:ss.mmm]
  if ((std::fprintf(mLogFile, "[%02d:%02d:%02d.%03d]", t.hour(), t.minute(),
                    t.second(), t.msec()) < 0) ||
      (std::fputs(msg, mLogFile) < 0) ||
      (std::fputs(NEW_LINE.c_str(), mLogFile) < 0) || std::fflush(mLogFile) ||
      (++mLogLineNum >= mMaxLineSize)) {
    std::fclose(mLogFile);
    adjustLog();

    resetFileName();
    QFile::rename(QString::fromStdString(nowPath), mFileName);

    mLogFile = openLogFile(QString::fromStdString(nowPath));
    mLogLineNum = 0;
  } else if (mReopenLineSize != 0 && (mLogLineNum % mReopenLineSize) == 0) {
    // 定期重开文件句柄，并写入日期分隔
    std::fclose(mLogFile);
    mLogFile = openLogFile(QString::fromStdString(nowPath));
    if (!mLogFile) return;
    const QDate d = dt.date();
    std::fprintf(mLogFile, "[Date:%04d-%02d-%02d]\n", d.year(), d.month(),
                 d.day());
  }
}

uint Logger::maxLogNum() const { return mMaxLogNum; }
void Logger::setMaxLogNum(uint maxLogSize) { mMaxLogNum = maxLogSize; }

uint Logger::maxStgSize() const { return mMaxStgSize; }
void Logger::setMaxStgSize(uint maxStgSize) { mMaxStgSize = maxStgSize; }

uint Logger::maxLineSize() const { return mMaxLineSize; }
void Logger::setMaxLineSize(uint maxLineSize) { mMaxLineSize = maxLineSize; }

uint Logger::reopenLineSize() const { return mReopenLineSize; }
void Logger::setReopenLineSize(uint reopenLineSize) {
  mReopenLineSize = reopenLineSize;
}

FILE* Logger::openLogFile(const QString& path) {
#ifdef Q_OS_WIN
  // Windows user profile paths may contain characters outside the ANSI codepage.
  return _wfopen(reinterpret_cast<const wchar_t*>(path.utf16()), L"a");
#else
  return std::fopen(QFile::encodeName(path).constData(), "a");
#endif
}

void Logger::resetFileName() {
  const QString stamp =
      QDateTime::currentDateTime().toString("yyyyMMdd_hhmmss");
  mFileName = QString::fromStdString(LOG_DIR) + "/" + stamp + ".log";
}

void Logger::adjustLog() {
  std::vector<std::string> fileNameVec;
  if (scanDir(LOG_DIR.c_str(), fileNameVec)) {
    std::vector<std::string> logVec;
    findLog(fileNameVec, logVec);

    std::sort(logVec.begin(), logVec.end());
    if (resize(
            logVec,
            static_cast<int>(logVec.size()) - static_cast<int>(mMaxLogNum) + 1,
            true)) {
      rm(LOG_DIR, logVec);
    }
  }
}

bool Logger::scanDir(const char* dirPath, std::vector<std::string>& fileNameVec,
                     unsigned char /*direntType*/) {
  QDir dir(QString::fromUtf8(dirPath));
  if (!dir.exists()) return false;

  // 只取文件名（不含路径），包含 "now.log" 与历史轮转日志
  const QStringList names = dir.entryList(QDir::Files, QDir::Name);
  fileNameVec.clear();
  fileNameVec.reserve(names.size());
  for (const QString& n : names) {
    fileNameVec.push_back(n.toStdString());
  }
  return true;
}

bool Logger::findLog(const std::vector<std::string>& vec,
                     std::vector<std::string>& logVec) {
  // 历史日志名形如：yyyyMMdd_hhmmss.log  长度= "20250101_235959.log" => 19
  const static std::size_t LOG_NAME_SIZE = 19;
  logVec.clear();
  for (const auto& fileName : vec) {
    if (fileName.size() == LOG_NAME_SIZE && fileName.find('_') == 8 &&
        fileName.rfind(".log") == 15) {
      logVec.push_back(fileName);
    }
  }
  return true;
}

void Logger::showFileName(const std::vector<std::string>& vec) {
  // 仅用于调试；保留空实现与原接口一致
  (void)vec;
}

bool Logger::resize(std::vector<std::string>& vec, int keepSize,
                    bool isSaveHead) {
  if (vec.empty() || keepSize <= 0) return false;

  long long eraseSize = static_cast<long long>(vec.size()) - keepSize;
  if (eraseSize <= 0) return false;

  if (isSaveHead) {
    vec.erase(vec.end() - eraseSize, vec.end());
  } else {
    vec.erase(vec.begin(), vec.begin() + eraseSize);
  }
  return true;
}

void Logger::rm(const std::string& dirPath,
                const std::vector<std::string>& vec) {
  const QString base = QString::fromStdString(dirPath);
  for (const auto& name : vec) {
    const QString fp = base + "/" + QString::fromStdString(name);
    QFile::remove(fp);
  }
}

void Logger::cleanLogFile() {
  // 如需保留与原版兼容的空函数体，可留空
}
