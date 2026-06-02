#ifndef CMDFRAME_H
#define CMDFRAME_H

#include <stdint.h>

class CmdFrame {
public:
  enum {
    MAX_PAYLOAD_LEN = 2560 + 100,
    CRC_LEN = 4,
    MAX_RAW_LEN = MAX_PAYLOAD_LEN + CRC_LEN,

    MAX_COBS_LEN = MAX_RAW_LEN + ((MAX_RAW_LEN + 253) / 254),
    MAX_FRAME_LEN = MAX_COBS_LEN + 1
  };

public:
  void clear();
  int payloadLen() const;
  uint32_t crc32() const;

  bool payload(char *out, int *len) const;
  bool setPayload(const char *payload, int len);

  bool cobsStream(char *out, int *len) const;
  bool setCobsStream(const char *cobsStream, int *len);

private:
  uint32_t m_crc32 = 0;

  int m_len = 0;
  char m_payload[MAX_PAYLOAD_LEN];

private:
  static uint32_t crc32Calc(const char *data, int len);
  static void writeU32BE(char *out, uint32_t v);
  static uint32_t readU32BE(const char *in);
  static int32_t cobsEncode(const char *input, int inputLen, char *output,
                            int outputCap);
  static int32_t cobsDecode(const char *input, int inputLen, char *output,
                            int outputCap);
};

#endif // CMDFRAME_H
