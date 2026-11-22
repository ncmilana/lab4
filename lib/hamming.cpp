#include "hamming.h"
#include <cstdint>
#include <vector>

namespace hamming {

    int CountParityBits(int data_bits) {
        int parity_bits = 1;
        while((1 << parity_bits) < data_bits + parity_bits + 1) {
            parity_bits++;
        }
        return parity_bits;
    }

    bool IsValidBlock(int block_bits, int data_bits) {
        if (data_bits <= 0) {
            return false;
        }
        return block_bits == data_bits + CountParityBits(data_bits) + 1;
    }

    bool IsParityPosition(int pos) {
        return (pos & (pos - 1)) == 0;
    }

    std::vector<uint8_t> PlaceBits(const std::vector<uint8_t>& data, int block_bits) {
        std::vector<uint8_t> block(block_bits, 0);
        int data_index = 0;
        for (int pos = 1; pos < block_bits; pos++) {
            if (!IsParityPosition(pos)) {
                block[pos] = data[data_index];
                data_index++;
            }
        }
        return block;
    }

    uint8_t SolveParityBit(const std::vector<uint8_t>& block, int parity_pos) {
        uint8_t result = 0;
        int block_bits = static_cast<int>(block.size());
        for (int pos = 1; pos < block_bits; pos++) {
            if ((parity_pos & pos) != 0){
                result = result ^ block[pos];
            }
        }
        return result;
    }

    uint8_t SolveAllParity(const std::vector<uint8_t>& block) {
        uint8_t result = 0;
        int block_bits = static_cast<int>(block.size());
        for (int pos = 1; pos < block_bits; pos++) {
            result = result ^ block[pos];
        }
        return result;
    }

    std::vector<uint8_t> EncodeBlock(const std::vector<uint8_t>& data, int block_bits) {
        std::vector<uint8_t> block = PlaceBits(data, block_bits);
        for(int pos = 1; pos < block_bits; pos++) {
            if (IsParityPosition(pos)){
                block[pos] = SolveParityBit(block, pos);
            }
        }
        block[0] = SolveAllParity(block);
        return block;
    }

    int SolveSyndrome(const std::vector<uint8_t>& block) {
        int syndrome = 0;
        int block_bits = static_cast<int>(block.size());
        for (int pos = 1; pos < block_bits; pos++) {
            if (IsParityPosition(pos)) {
                if(SolveParityBit(block, pos) == 1){
                    syndrome += pos;
                }
            }
        }
        return syndrome;
    }

    bool FixBlock(std::vector<uint8_t>& block){
        int syndrome = SolveSyndrome(block);
        uint8_t all_parity = SolveAllParity(block);

        int block_bits = static_cast<int>(block.size());
        
        if (syndrome == 0  && block[0] == all_parity) {
            return true;
        } else if (block[0] != all_parity) {
            if (syndrome < block_bits) {
                block[syndrome] ^= 1; 
                return true;
            }
        }
        return false;
    }

    std::vector<uint8_t> ExtractBits(const std::vector<uint8_t>& block) {
        std::vector<uint8_t> data;
        int block_bits = static_cast<int>(block.size());
        for (int pos = 1; pos < block_bits; pos++) {
            if (!IsParityPosition(pos)) {
                data.push_back(block[pos]);
            }
        }
        return data;
    }

    std::vector<uint8_t> BytesToBits(const std::vector<uint8_t>& bytes) {
        std::vector<uint8_t> bits;
        int bytes_size = static_cast<int>(bytes.size());
        for (int i = 0; i < bytes_size; i++) {
            for (int j = 7; j >= 0; j--) {
                bits.push_back((bytes[i] >> j) & 1);
            }
        }
        return bits;
    }

    std::vector<uint8_t> BitsToBytes(const std::vector<uint8_t>& bits) {
        std::vector<uint8_t> bytes;
        int bits_size = static_cast<int>(bits.size());
        for (int i = 0; i < bits_size; i += 8) {
            uint8_t byte = 0;
            for (int j = 0; j < 8; j++) {
                byte = static_cast<uint8_t>(byte * 2 + bits[i + j]);
            }
            bytes.push_back(byte);
        }
        return bytes;
    }

    std::vector<uint8_t> CutBits(const std::vector<uint8_t>& bits, int start, int count) {
        std::vector<uint8_t> piece;
        for (int i = start; i < start + count; ++i) {
            piece.push_back(bits[i]);
        }
        return piece;
    }
    
    void AppendBits(std::vector<uint8_t>& result, const std::vector<uint8_t>& source) {
        for (int i = 0; i < static_cast<int>(source.size()); ++i) {
            result.push_back(source[i]);
        }
    }

    std::vector<uint8_t> EncodeChunk(const std::vector<uint8_t>& chunk, int block_bits, int data_bits) {
        std::vector<uint8_t> bits = BytesToBits(chunk);
        std::vector<uint8_t> result;
        for(int part = 0; part < 8; part++) {
            std::vector<uint8_t> piece = CutBits(bits, part * data_bits, data_bits);
            std::vector<uint8_t> block = EncodeBlock(piece, block_bits);
            AppendBits(result, block);
        }
        return BitsToBytes(result);
    }

    bool DecodeChunk(const std::vector<uint8_t>& chunk, int block_bits, std::vector<uint8_t>& data) {
        std::vector<uint8_t> bits = BytesToBits(chunk);
        std::vector<uint8_t> result;
        for (int part = 0; part < 8; part++) {
            std::vector<uint8_t> block = CutBits(bits, part * block_bits, block_bits);
            if (!FixBlock(block)) {
                return false;
            }
            std::vector<uint8_t> piece = ExtractBits(block);
            AppendBits(result, piece);
        }
        data = BitsToBytes(result);
        return true;
    }
}  // namespace hamming