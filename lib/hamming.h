#pragma once
#include <vector>
#include <cstdint>

namespace hamming {

    bool IsValidBlock(int block_bits, int data_bits);

    std::vector<uint8_t> EncodeBlock(const std::vector<uint8_t>& data, int block_bits);

    bool FixBlock(std::vector<uint8_t>& block);

    std::vector<uint8_t> ExtractBits(const std::vector<uint8_t>& block);

    std::vector<uint8_t> EncodeChunk(const std::vector<uint8_t>& chunk, int block_bits, int data_bits);

    bool DecodeChunk(const std::vector<uint8_t>& chunk, int block_bits, std::vector<uint8_t>& data);
}  // namespace hamming