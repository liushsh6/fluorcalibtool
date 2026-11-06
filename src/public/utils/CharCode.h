#ifndef CHARCODE_H
#define CHARCODE_H

// 检测当前系统是否为小端模式
bool isLittleEndian() {
  union {
    uint32_t num;
    unsigned char bytes[sizeof(uint32_t)];
  } test = {1};
  return test.bytes[0] == 1;
}

// 模板函数：交换数据字节顺序
template <typename T> T swapEndian(const T &val) {
  T ret;
  const unsigned char *src = reinterpret_cast<const unsigned char *>(&val);
  unsigned char *dst = reinterpret_cast<unsigned char *>(&ret);
  for (std::size_t i = 0; i < sizeof(T); ++i) {
    dst[i] = src[sizeof(T) - 1 - i];
  }
  return ret;
}

// 序列化函数：将数据转换为小端格式并复制到 buffer 中
template <typename T> void serialize(const T &input, unsigned char *buffer) {
  T tmp = input;
  // 如果当前系统非小端（即大端），需要交换成小端
  if (!isLittleEndian()) {
    tmp = swapEndian<T>(input);
  }
  memcpy(buffer, &tmp, sizeof(T));
}

// 反序列化函数：从 buffer 中读取数据，并转换为当前系统字节序
template <typename T> T deserialize(const unsigned char *buffer) {
  T tmp;
  memcpy(&tmp, buffer, sizeof(T));
  // 如果当前系统非小端，则反向交换回来（恢复为本机字节序）
  if (!isLittleEndian()) {
    tmp = swapEndian<T>(tmp);
  }
  return tmp;
}

#endif // CHARCODE_H
