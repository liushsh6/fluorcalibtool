#ifndef HXW523_H
#define HXW523_H

#include <QAbstractSocket>
#include <QObject>
#include <QSerialPort>
#include <QTimer>

#define HXW523_TIMEOUT_MAX 1000
#define SEND_BASE_LEN 5
#define MAX_FRAME_LEN 64

class HXW523 : public QObject {
  Q_OBJECT
 public:
  // 读卡器操作指令
  enum CardCmd {
    ECC_Buzzer = 0x16,          // 蜂鸣器
    ECC_GetUid = 0x20,          // 获取 UID
    ECC_ReadBlock = 0x21,       // 读扇区块数据
    ECC_WriteBlock = 0x22,      // 写扇区块数据
    ECC_CloseAntenna = 0x25,    // 关闭天线
    ECC_Authentication = 0x27,  // 鉴权

    ECC_Delay = 0xee
  };

  // 读卡器处理状态
  enum CardStatus {
    ECS_Success = 0x00,     // 命令执行成功
    ECS_ParmFail = 0x01,    // 命令参数错误
    ECS_NoCard = 0x10,      // 卡片不存在
    ECS_ReadFail = 0x11,    // 读扇区失败
    ECS_WriteFail = 0x12,   // 写扇区失败
    ECS_PassedFail = 0x13,  // 验证密码失败
    ECS_CardNoRegi = 0x21,  // 卡片未注册
    ECS_Reserved0 = 0x20,   // 钱包初始化地址错误
    ECS_Reserved1 = 0x22,   // 充值超过上限
    ECS_Reserved2 = 0x23,   // 卡片余额不足
    ECS_Reserved3 = 0x24,   // 充值失败
    ECS_Reserved4 = 0x25,   // 扣费失败
  };

  // 协议错误
  enum ProtocolError {
    EPE_Timeout = 0,
    EPE_CmdErr,
    EPE_CheckSumErr,
  };

 public:
  explicit HXW523(QObject *parent = nullptr);

  bool open(QString dev);
  void close();
  bool isOpen();
  bool sendCmd(CardCmd cmd, const QByteArray &data = QByteArray(),
               int timout = HXW523_TIMEOUT_MAX);

 signals:
  void protocolError(HXW523::ProtocolError);
  void recvFrame(HXW523::CardCmd, HXW523::CardStatus, QByteArray);
  void closing();

 private slots:
  void receiveInfo();
  void onRecvTimeout();
  void handError(QSerialPort::SerialPortError);

 private:
  enum FrameFormat {
    EFF_Head = 0x34,
    EFF_Tail = 0x35,
  };
  /*----------------------------------
   *Head|CTRL|STATUS|LEN|Code| Data |TAIL
   *----------------------------------*/

  QSerialPort *m_serialPort;
  QTimer *m_timer;

  CardCmd m_currCmd;
};

#endif  // HXW523_H
