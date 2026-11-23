#include "Logger.h"

#include <cstdio>
#include <QStandardPaths>
#include <QRegularExpression>

const std::string Logger::NEW_LINE = "\n";
const std::string Logger::NOW_FILE_NAME = "now.log";

Logger::Logger()
    : mLogFile{nullptr}, mLogLineNum{0}, mMaxLineSize{3000},
      mMaxStgSize{2 * 1024 * 1024}, /** 2M, about 13500 line **/
      mMaxLogNum{5}, mReopenLineSize{100},
      LOG_DIR{(QStandardPaths::writableLocation(
                   QStandardPaths::AppLocalDataLocation) +
               "/logs")
                  .toStdString()} {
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

void Logger::operator()(QtMsgType msgType, const char *msg) {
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

  const char *level = "INFO";
  switch (msgType) {
  case QtDebugMsg:
    level = "DEBUG";
    break;
  case QtWarningMsg:
    level = "WARN";
    break;
  case QtCriticalMsg:
    level = "ERROR";
    break;
  case QtFatalMsg:
    level = "FATAL";
    break;
  case QtInfoMsg:
    break;
  }
  const bool failed =
      std::fprintf(mLogFile, "[%02d:%02d:%02d.%03d][%s] ", t.hour(), t.minute(),
                   t.second(), t.msec(), level) < 0 ||
      std::fputs(msg, mLogFile) < 0 ||
      std::fputs(NEW_LINE.c_str(), mLogFile) < 0 || std::fflush(mLogFile) != 0;
  const long offset = failed ? -1 : std::ftell(mLogFile);
  ++mLogLineNum;
  if (failed || mLogLineNum >= mMaxLineSize ||
      (offset >= 0 && static_cast<quint64>(offset) >= mMaxStgSize)) {
    std::fclose(mLogFile);
    resetFileName();
    if (!QFile::rename(QString::fromStdString(nowPath), mFileName))
      std::fprintf(stderr, "Unable to rotate runtime log\n");
    else
      adjustLog();
    mLogFile = openLogFile(QString::fromStdString(nowPath));
    mLogLineNum = 0;
  } else if (mReopenLineSize != 0 && (mLogLineNum % mReopenLineSize) == 0) {
    // 定期重开文件句柄，并写入日期分隔
    std::fclose(mLogFile);
    mLogFile = openLogFile(QString::fromStdString(nowPath));
    if (!mLogFile)
      return;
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

FILE *Logger::openLogFile(const QString &path) {
#ifdef Q_OS_WIN
  // Windows user profile paths may contain characters outside the ANSI codepage.
  return _wfopen(reinterpret_cast<const wchar_t *>(path.utf16()), L"a");
#else
  return std::fopen(QFile::encodeName(path).constData(), "a");
#endif
}

void Logger::resetFileName() {
  const QString stamp =
      QDateTime::currentDateTime().toString("yyyyMMdd_hhmmss");
  const QString directory = QString::fromStdString(LOG_DIR);
  const QString base = directory + "/" + stamp;

  // Retention can remove the unsuffixed archive while keeping _0001, _0002,
  // etc. Reusing the unsuffixed name would sort a *new* archive before those
  // older ones, causing adjustLog() to discard the newest messages.
  int nextSuffix = 0;
  const QString prefix = stamp + "_";
  const QDir logs(directory);
  for (const QString &name :
       logs.entryList(QStringList{stamp + "*.log"}, QDir::Files)) {
    if (name == stamp + ".log") {
      nextSuffix = std::max(nextSuffix, 1);
      continue;
    }
    if (!name.startsWith(prefix) || !name.endsWith(".log"))
      continue;
    const QString suffixText =
        name.mid(prefix.size(), name.size() - prefix.size() - 4);
    bool ok = false;
    const int suffix = suffixText.toInt(&ok);
    if (ok && suffixText.size() >= 4 && suffix >= 0)
      nextSuffix = std::max(nextSuffix, suffix + 1);
  }

  QString candidate;
  do {
    candidate =
        base +
        (nextSuffix == 0 ? QString()
                         : QString("_%1").arg(nextSuffix, 4, 10, QChar('0'))) +
        ".log";
    ++nextSuffix;
  } while (QFileInfo::exists(candidate));
  mFileName = candidate;
}

void Logger::adjustLog() {
  std::vector<std::string> fileNameVec;
  if (scanDir(LOG_DIR.c_str(), fileNameVec)) {
    std::vector<std::string> logVec;
    findLog(fileNameVec, logVec);

    std::sort(logVec.begin(), logVec.end(),
              [](const std::string &left, const std::string &right) {
                const int timestampOrder = left.compare(0, 15, right, 0, 15);
                if (timestampOrder != 0)
                  return timestampOrder < 0;
                // Sequence numbers are padded to at least four digits.
                if (left.size() != right.size())
                  return left.size() < right.size();
                return left < right;
              });
    // Discard the oldest archives in timestamp and numeric sequence order.
    if (logVec.size() > mMaxLogNum) {
      const auto removeCount = logVec.size() - mMaxLogNum;
      const std::vector<std::string> expired(logVec.begin(),
                                             logVec.begin() + removeCount);
      rm(LOG_DIR, expired);
    }
  }
}

bool Logger::scanDir(const char *dirPath, std::vector<std::string> &fileNameVec,
                     unsigned char /*direntType*/) {
  QDir dir(QString::fromUtf8(dirPath));
  if (!dir.exists())
    return false;

  // 只取文件名（不含路径），包含 "now.log" 与历史轮转日志
  const QStringList names = dir.entryList(QDir::Files, QDir::Name);
  fileNameVec.clear();
  fileNameVec.reserve(names.size());
  for (const QString &n : names) {
    fileNameVec.push_back(n.toStdString());
  }
  return true;
}

bool Logger::findLog(const std::vector<std::string> &vec,
                     std::vector<std::string> &logVec) {
  static const QRegularExpression pattern(
      QStringLiteral("^[0-9]{8}_[0-9]{6}(?:_[0-9]{4,})?\\.log$"));
  logVec.clear();
  for (const auto &fileName : vec)
    if (pattern.match(QString::fromStdString(fileName)).hasMatch())
      logVec.push_back(fileName);
  return true;
}

void Logger::rm(const std::string &dirPath,
                const std::vector<std::string> &vec) {
  const QString base = QString::fromStdString(dirPath);
  for (const auto &name : vec) {
    const QString fp = base + "/" + QString::fromStdString(name);
    QFile::remove(fp);
  }
}
