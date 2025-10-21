#ifndef QRCODE_QRENCODER_H
#define QRCODE_QRENCODER_H

#include <QString>
#include <string>

#include "Database/Po/ItemPo.h"

namespace qr {

// Encode ItemPo into protobuf payload, compress, then base45 encode.
std::string encodeItemToBase45(const ItemPtr& item);

}

#endif  // QRCODE_QRENCODER_H
