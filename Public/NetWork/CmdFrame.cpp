#include "CmdFrame.h"

#include <cstring>

void CmdFrame::clear() {
  m_crc32 = 0u;
  m_len = 0;
}

int CmdFrame::payloadLen() const { return m_len; }

uint32_t CmdFrame::crc32() const { return m_crc32; }

bool CmdFrame::setPayload(const char *payload, int len) {
  clear();

  if (len < 0 || len > MAX_PAYLOAD_LEN) {
    return false;
  }

  if (len > 0 && payload == NULL) {
    return false;
  }

  if (len > 0) {
    std::memcpy(m_payload, payload, static_cast<size_t>(len));
  }

  m_len = len;
  m_crc32 = crc32Calc(m_payload, m_len);
  return true;
}

bool CmdFrame::cobsStream(char *out, int *len) const {
  if (out == NULL || len == NULL || *len <= 0) {
    if (len != NULL) {
      *len = 0;
    }
    return false;
  }

  const int outputCap = *len;
  *len = 0;

  char raw[MAX_RAW_LEN];
  const int rawLen = m_len + CRC_LEN;

  if (m_len > 0) {
    std::memcpy(raw, m_payload, static_cast<size_t>(m_len));
  }
  writeU32BE(raw + m_len, m_crc32);

  // Reserve 1 byte for the trailing 0x00 delimiter.
  const int encodedLen = cobsEncode(raw, rawLen, out, outputCap - 1);
  if (encodedLen <= 0) {
    return false;
  }

  out[encodedLen] = 0;
  *len = encodedLen + 1;
  return true;
}

bool CmdFrame::setCobsStream(const char *cobsStream, int *len) {
  clear();

  if (cobsStream == NULL || len == NULL || *len <= 0) {
    if (len != NULL) {
      *len = 0;
    }
    return false;
  }

  const int inputLen = *len;
  const void *delimiter =
      std::memchr(cobsStream, 0, static_cast<size_t>(inputLen));

  int encodedLen = inputLen;
  int consumedLen = inputLen;

  if (delimiter != NULL) {
    encodedLen =
        static_cast<int>(static_cast<const char *>(delimiter) - cobsStream);
    consumedLen = encodedLen + 1;
  }

  *len = consumedLen;

  if (encodedLen <= 0 || encodedLen > MAX_COBS_LEN) {
    return false;
  }

  char raw[MAX_RAW_LEN];
  const int rawLen = cobsDecode(cobsStream, encodedLen, raw, MAX_RAW_LEN);
  if (rawLen < CRC_LEN || rawLen > MAX_RAW_LEN) {
    return false;
  }

  const int payloadLenValue = rawLen - CRC_LEN;
  if (payloadLenValue > MAX_PAYLOAD_LEN) {
    return false;
  }

  const uint32_t receivedCrc = readU32BE(raw + payloadLenValue);
  const uint32_t calculatedCrc = crc32Calc(raw, payloadLenValue);
  if (receivedCrc != calculatedCrc) {
    return false;
  }

  if (payloadLenValue > 0) {
    std::memcpy(m_payload, raw, static_cast<size_t>(payloadLenValue));
  }

  m_len = payloadLenValue;
  m_crc32 = receivedCrc;
  return true;
}

bool CmdFrame::payload(char *out, int *len) const {
  if (out == NULL || len == NULL || *len < m_len) {
    if (len != NULL) {
      *len = 0;
    }
    return false;
  }

  if (m_len > 0) {
    std::memcpy(out, m_payload, static_cast<size_t>(m_len));
  }

  *len = m_len;
  return true;
}

uint32_t CmdFrame::crc32Calc(const char *data, int len) {
  uint32_t crc = 0xFFFFFFFFu;

  if (data == NULL || len <= 0) {
    return 0u;
  }

  for (int i = 0; i < len; ++i) {
    crc ^= static_cast<uint8_t>(data[i]);

    for (int bit = 0; bit < 8; ++bit) {
      if ((crc & 1u) != 0u) {
        crc = (crc >> 1) ^ 0xEDB88320u;
      } else {
        crc >>= 1;
      }
    }
  }

  return crc ^ 0xFFFFFFFFu;
}

void CmdFrame::writeU32BE(char *out, uint32_t v) {
  out[0] = static_cast<char>((v >> 24) & 0xFFu);
  out[1] = static_cast<char>((v >> 16) & 0xFFu);
  out[2] = static_cast<char>((v >> 8) & 0xFFu);
  out[3] = static_cast<char>(v & 0xFFu);
}

uint32_t CmdFrame::readU32BE(const char *in) {
  return (static_cast<uint32_t>(static_cast<uint8_t>(in[0])) << 24) |
         (static_cast<uint32_t>(static_cast<uint8_t>(in[1])) << 16) |
         (static_cast<uint32_t>(static_cast<uint8_t>(in[2])) << 8) |
         static_cast<uint32_t>(static_cast<uint8_t>(in[3]));
}

int32_t CmdFrame::cobsEncode(const char *input, int inputLen, char *output,
                             int outputCap) {
  if (output == NULL || outputCap <= 0 || inputLen < 0) {
    return -1;
  }

  if (inputLen > 0 && input == NULL) {
    return -1;
  }

  const uint8_t *readPtr = reinterpret_cast<const uint8_t *>(input);
  const uint8_t *readEnd = readPtr + inputLen;

  uint8_t *writeStart = reinterpret_cast<uint8_t *>(output);
  uint8_t *writePtr = writeStart;
  uint8_t *writeEnd = writeStart + outputCap;

  if (writePtr >= writeEnd) {
    return -1;
  }

  uint8_t *codePtr = writePtr++;
  uint8_t code = 1;

  while (readPtr < readEnd) {
    const size_t remain = static_cast<size_t>(readEnd - readPtr);
    const size_t searchLen = remain > 254u ? 254u : remain;

    const uint8_t *zeroPtr =
        static_cast<const uint8_t *>(std::memchr(readPtr, 0, searchLen));

    size_t copyLen = 0u;
    if (zeroPtr != NULL) {
      copyLen = static_cast<size_t>(zeroPtr - readPtr);
    } else {
      copyLen = searchLen;
    }

    if (copyLen > 0u) {
      if (static_cast<size_t>(writeEnd - writePtr) < copyLen) {
        return -1;
      }

      std::memcpy(writePtr, readPtr, copyLen);
      writePtr += copyLen;
      readPtr += copyLen;
      code = static_cast<uint8_t>(code + copyLen);
    }

    if (code == 0xFFu) {
      *codePtr = 0xFFu;

      if (readPtr >= readEnd) {
        return static_cast<int32_t>(writePtr - writeStart);
      }

      if (writePtr >= writeEnd) {
        return -1;
      }

      codePtr = writePtr++;
      code = 1;
      continue;
    }

    if (readPtr < readEnd && *readPtr == 0u) {
      *codePtr = code;
      ++readPtr;

      if (writePtr >= writeEnd) {
        return -1;
      }

      codePtr = writePtr++;
      code = 1;
      continue;
    }
  }

  *codePtr = code;
  return static_cast<int32_t>(writePtr - writeStart);
}

int32_t CmdFrame::cobsDecode(const char *input, int inputLen, char *output,
                             int outputCap) {
  if (input == NULL || output == NULL || inputLen <= 0 || outputCap < 0) {
    return -1;
  }

  const uint8_t *readPtr = reinterpret_cast<const uint8_t *>(input);
  const uint8_t *readEnd = readPtr + inputLen;

  uint8_t *writeStart = reinterpret_cast<uint8_t *>(output);
  uint8_t *writePtr = writeStart;
  uint8_t *writeEnd = writeStart + outputCap;

  while (readPtr < readEnd) {
    const uint8_t code = *readPtr++;

    if (code == 0u) {
      return -1;
    }

    const int copyLen = static_cast<int>(code) - 1;

    if (readPtr + copyLen > readEnd) {
      return -1;
    }

    if (writePtr + copyLen > writeEnd) {
      return -1;
    }

    if (copyLen > 0) {
      std::memcpy(writePtr, readPtr, static_cast<size_t>(copyLen));
      writePtr += copyLen;
      readPtr += copyLen;
    }

    if (code < 0xFFu && readPtr < readEnd) {
      if (writePtr >= writeEnd) {
        return -1;
      }
      *writePtr++ = 0u;
    }
  }

  return static_cast<int32_t>(writePtr - writeStart);
}
