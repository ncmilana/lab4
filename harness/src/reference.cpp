#include "reference.h"

#include <cstdint>
#include <string>
#include <vector>

namespace ref {

bool IsPowerOfTwo(int value) {
  if (value <= 0) {
    return false;
  }
  for (int current = 1; current <= value; current *= 2) {
    if (current == value) {
      return true;
    }
  }
  return false;
}

std::vector<int> DataPositions(int block_bits) {
  std::vector<int> positions;
  for (int pos = 1; pos < block_bits; ++pos) {
    if (!IsPowerOfTwo(pos)) {
      positions.push_back(pos);
    }
  }
  return positions;
}

int BlockBitsFor(int data_bits) {
  if (data_bits <= 0) {
    return 0;
  }
  for (int block_bits = 2; block_bits <= 8192; ++block_bits) {
    if (static_cast<int>(DataPositions(block_bits).size()) == data_bits) {
      return block_bits;
    }
  }
  return 0;
}

int ParityBitsFor(int data_bits) {
  const int block_bits = BlockBitsFor(data_bits);
  if (block_bits == 0) {
    return 0;
  }
  return block_bits - data_bits - 1;
}

bool ValidPair(int block_bits, int data_bits) {
  if (data_bits <= 0) {
    return false;
  }
  return block_bits == BlockBitsFor(data_bits);
}

Bits ToBits(const Bytes& bytes) {
  Bits bits;
  bits.reserve(bytes.size() * 8);
  for (std::uint64_t index = 0; index < bytes.size(); ++index) {
    for (int shift = 7; shift >= 0; --shift) {
      bits.push_back(static_cast<std::uint8_t>((bytes[index] >> shift) & 1));
    }
  }
  return bits;
}

Bytes ToBytes(const Bits& bits) {
  Bytes bytes;
  for (std::uint64_t index = 0; index + 8 <= bits.size(); index += 8) {
    std::uint8_t value = 0;
    for (int shift = 0; shift < 8; ++shift) {
      value = static_cast<std::uint8_t>((value << 1) | (bits[index + shift] & 1));
    }
    bytes.push_back(value);
  }
  return bytes;
}

namespace {

int ParityOf(const Bits& block, int block_bits, int mask) {
  int ones = 0;
  for (int pos = 1; pos < block_bits; ++pos) {
    if ((pos & mask) != 0) {
      ones += block[static_cast<std::uint64_t>(pos)] & 1;
    }
  }
  return ones % 2;
}

int TotalParity(const Bits& block, int block_bits) {
  int ones = 0;
  for (int pos = 1; pos < block_bits; ++pos) {
    ones += block[static_cast<std::uint64_t>(pos)] & 1;
  }
  return ones % 2;
}

}  // namespace

Bits EncodeBlock(const Bits& data, int block_bits) {
  Bits block(static_cast<std::uint64_t>(block_bits), 0);
  const std::vector<int> positions = DataPositions(block_bits);
  for (std::uint64_t index = 0; index < positions.size(); ++index) {
    block[static_cast<std::uint64_t>(positions[index])] =
        static_cast<std::uint8_t>(data[index] & 1);
  }
  for (int mask = 1; mask < block_bits; mask *= 2) {
    block[static_cast<std::uint64_t>(mask)] =
        static_cast<std::uint8_t>(ParityOf(block, block_bits, mask));
  }
  block[0] = static_cast<std::uint8_t>(TotalParity(block, block_bits));
  return block;
}

Bits BlockData(const Bits& block, int block_bits) {
  Bits data;
  const std::vector<int> positions = DataPositions(block_bits);
  for (std::uint64_t index = 0; index < positions.size(); ++index) {
    data.push_back(block[static_cast<std::uint64_t>(positions[index])]);
  }
  return data;
}

Status FixBlock(Bits& block) {
  const int block_bits = static_cast<int>(block.size());
  int syndrome = 0;
  for (int mask = 1; mask < block_bits; mask *= 2) {
    if (ParityOf(block, block_bits, mask) == 1) {
      syndrome += mask;
    }
  }
  const bool parity_matches = TotalParity(block, block_bits) == (block[0] & 1);
  if (syndrome == 0 && parity_matches) {
    return Status::kClean;
  }
  if (!parity_matches && syndrome < block_bits) {
    block[static_cast<std::uint64_t>(syndrome)] ^= 1;
    return Status::kCorrected;
  }
  return Status::kBroken;
}

Bytes EncodeChunk(const Bytes& chunk, int block_bits, int data_bits) {
  const Bits bits = ToBits(chunk);
  Bits all;
  for (int part = 0; part < 8; ++part) {
    const std::uint64_t from = static_cast<std::uint64_t>(part) *
                               static_cast<std::uint64_t>(data_bits);
    const Bits piece(bits.begin() + static_cast<std::int64_t>(from),
                     bits.begin() + static_cast<std::int64_t>(from) + data_bits);
    const Bits block = EncodeBlock(piece, block_bits);
    all.insert(all.end(), block.begin(), block.end());
  }
  return ToBytes(all);
}

bool DecodeChunk(const Bytes& chunk, int block_bits, int data_bits, Bytes& data) {
  const Bits bits = ToBits(chunk);
  Bits all;
  for (int part = 0; part < 8; ++part) {
    const std::uint64_t from = static_cast<std::uint64_t>(part) *
                               static_cast<std::uint64_t>(block_bits);
    Bits block(bits.begin() + static_cast<std::int64_t>(from),
               bits.begin() + static_cast<std::int64_t>(from) + block_bits);
    if (FixBlock(block) == Status::kBroken) {
      return false;
    }
    const Bits piece = BlockData(block, block_bits);
    all.insert(all.end(), piece.begin(), piece.end());
  }
  data = ToBytes(all);
  return true;
}

std::uint64_t SectionSize(std::uint64_t size, int block_bits, int data_bits) {
  const std::uint64_t chunk = static_cast<std::uint64_t>(data_bits);
  const std::uint64_t parts = (size + chunk - 1) / chunk;
  return parts * static_cast<std::uint64_t>(block_bits);
}

Bytes EncodeSection(const Bytes& data, int block_bits, int data_bits) {
  Bytes encoded;
  const std::uint64_t step = static_cast<std::uint64_t>(data_bits);
  for (std::uint64_t from = 0; from < data.size(); from += step) {
    Bytes chunk;
    for (std::uint64_t index = from; index < from + step && index < data.size();
         ++index) {
      chunk.push_back(data[index]);
    }
    chunk.resize(step, 0);
    Append(encoded, EncodeChunk(chunk, block_bits, data_bits));
  }
  return encoded;
}

bool DecodeSection(const Bytes& encoded, std::uint64_t size, int block_bits,
                   int data_bits, Bytes& data) {
  data.clear();
  const std::uint64_t parts =
      (size + static_cast<std::uint64_t>(data_bits) - 1) /
      static_cast<std::uint64_t>(data_bits);
  if (encoded.size() < parts * static_cast<std::uint64_t>(block_bits)) {
    return false;
  }
  for (std::uint64_t part = 0; part < parts; ++part) {
    const std::uint64_t from = part * static_cast<std::uint64_t>(block_bits);
    const Bytes chunk(encoded.begin() + static_cast<std::int64_t>(from),
                      encoded.begin() + static_cast<std::int64_t>(from) + block_bits);
    Bytes piece;
    if (!DecodeChunk(chunk, block_bits, data_bits, piece)) {
      return false;
    }
    Append(data, piece);
  }
  data.resize(size);
  return true;
}

Bytes Number(std::uint64_t value, int byte_count) {
  Bytes bytes;
  for (int index = byte_count - 1; index >= 0; --index) {
    bytes.push_back(static_cast<std::uint8_t>((value >> (8 * index)) & 255));
  }
  return bytes;
}

Bytes RawHeader(const std::string& name, std::uint64_t size) {
  Bytes header = Number(static_cast<std::uint64_t>(name.size()), 2);
  Append(header, Number(size, 8));
  return header;
}

Bytes ParamsSection(int block_bits, int data_bits) {
  Bytes params = Number(static_cast<std::uint64_t>(block_bits), 2);
  Append(params, Number(static_cast<std::uint64_t>(data_bits), 2));
  return EncodeSection(params, 8, 4);
}

Bytes BuildArchive(int block_bits, int data_bits, const std::vector<Item>& items) {
  Bytes archive = ParamsSection(block_bits, data_bits);
  for (std::uint64_t index = 0; index < items.size(); ++index) {
    const Item& item = items[index];
    Append(archive, EncodeSection(RawHeader(item.name, item.data.size()),
                                  block_bits, data_bits));
    Append(archive, EncodeSection(FromString(item.name), block_bits, data_bits));
    Append(archive, EncodeSection(item.data, block_bits, data_bits));
  }
  return archive;
}

namespace {

bool TakeSection(const Bytes& archive, std::uint64_t& offset, std::uint64_t size,
                 int block_bits, int data_bits, Bytes& data) {
  const std::uint64_t encoded_size = SectionSize(size, block_bits, data_bits);
  if (offset + encoded_size > archive.size()) {
    return false;
  }
  const Bytes encoded(
      archive.begin() + static_cast<std::int64_t>(offset),
      archive.begin() + static_cast<std::int64_t>(offset + encoded_size));
  offset += encoded_size;
  return DecodeSection(encoded, size, block_bits, data_bits, data);
}

}  // namespace

bool ParseArchive(const Bytes& archive, int& block_bits, int& data_bits,
                  std::vector<Item>& items) {
  items.clear();
  std::uint64_t offset = 0;
  Bytes params;
  if (!TakeSection(archive, offset, 4, 8, 4, params)) {
    return false;
  }
  block_bits = (params[0] << 8) | params[1];
  data_bits = (params[2] << 8) | params[3];
  if (!ValidPair(block_bits, data_bits)) {
    return false;
  }
  while (offset < archive.size()) {
    Bytes header;
    if (!TakeSection(archive, offset, 10, block_bits, data_bits, header)) {
      return false;
    }
    std::uint64_t name_size = (static_cast<std::uint64_t>(header[0]) << 8) | header[1];
    std::uint64_t file_size = 0;
    for (int index = 0; index < 8; ++index) {
      file_size = file_size * 256 + header[static_cast<std::uint64_t>(2 + index)];
    }
    Bytes name;
    if (!TakeSection(archive, offset, name_size, block_bits, data_bits, name)) {
      return false;
    }
    Item item;
    item.name = ToString(name);
    if (!TakeSection(archive, offset, file_size, block_bits, data_bits, item.data)) {
      return false;
    }
    items.push_back(item);
  }
  return true;
}

void Append(Bytes& target, const Bytes& tail) {
  target.insert(target.end(), tail.begin(), tail.end());
}

Bytes FromString(const std::string& text) {
  Bytes bytes;
  for (std::uint64_t index = 0; index < text.size(); ++index) {
    bytes.push_back(static_cast<std::uint8_t>(text[index]));
  }
  return bytes;
}

std::string ToString(const Bytes& bytes) {
  std::string text;
  for (std::uint64_t index = 0; index < bytes.size(); ++index) {
    text += static_cast<char>(bytes[index]);
  }
  return text;
}

}  // namespace ref
