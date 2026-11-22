#include "storage.h"
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>
#include <cstddef>
#include <ios>  
#include "hamming.h"

namespace storage {
    constexpr int kParamsBlockBits = 8;
    constexpr int kParamsDataBits = 4;
    constexpr int kMetaSize = 10;

    void AppendNumber(std::vector<uint8_t>& bytes, uint64_t value, int byte_count) {
    for (int i = byte_count - 1; i >= 0; --i) {
        bytes.push_back(static_cast<uint8_t>((value >> (8 * i)) & 255));
    }
    }

    uint64_t ReadNumber(const std::vector<uint8_t>& bytes, int& position, int byte_count) {
    uint64_t value = 0;
    for (int i = 0; i < byte_count; ++i) {
        value = value * 256 + bytes[position];
        ++position;
    }
    return value;
    }

    uint64_t EncodedSize(uint64_t size, int block_bits, int data_bits) {
        uint64_t data_size = static_cast<uint64_t> (data_bits);
        uint64_t block_size = static_cast<uint64_t> (block_bits);
        uint64_t parts = (size + (data_size - 1))/ data_size;
        uint64_t res = parts * block_size;
        return res;
    }

    void WriteBytes(std::ofstream& out, const std::vector<uint8_t>& bytes) {
        int bytes_size = static_cast<int> (bytes.size());
        for (int i = 0; i < bytes_size; i++) {
            char byte = static_cast<char> (bytes[i]);
            out.put(byte);
        }
    }

    bool ReadBytes(std::ifstream& in, int count, std::vector<uint8_t>& bytes) {
        bytes.clear();
        for (int i = 0; i < count; i++) {
            char symbol;

            if (in.get(symbol)) {
                uint8_t byte = static_cast<uint8_t>(symbol);
                bytes.push_back(byte);
            } else {
                return false;
            }
            
        }
        return true;
    }

    void WriteChunk(std::ofstream& out, std::vector<uint8_t>& chunk, int block_bits, int data_bits) {
        while (static_cast<int>(chunk.size()) < data_bits) {
            chunk.push_back(0);
        }
        WriteBytes(out, hamming::EncodeChunk(chunk, block_bits, data_bits));
    }

    bool ReadChunk(std::ifstream& in, int block_bits, int data_bits, uint64_t& count, std::vector<uint8_t>& decoded) {
        std::vector<uint8_t> encoded;
        if (!ReadBytes(in, block_bits, encoded)) {
            return false;
        }
        if (!hamming::DecodeChunk(encoded, block_bits, decoded)) {
            return false;
        }
        uint64_t data_size = static_cast<uint64_t>(data_bits);
        if (count < data_size) {
            decoded.resize(static_cast<size_t>(count));
            count = 0;
        } else {
            count -= data_size;
        }
        return true;
    }

    void WriteSection(std::ofstream& out, const std::vector<uint8_t>& bytes, int block_bits, int data_bits) {
        std::vector<uint8_t> chunk;
        for (uint8_t byte : bytes) {
            chunk.push_back(byte);
            if (static_cast<int>(chunk.size()) == data_bits) {
                WriteBytes(out, hamming::EncodeChunk(chunk, block_bits, data_bits));
                chunk.clear();
            }
        }
        if (!chunk.empty()) {
            WriteChunk(out, chunk, block_bits, data_bits);
        }
    }

    bool ReadSection(std::ifstream& in, uint64_t size, int block_bits, int data_bits, std::vector<uint8_t>& bytes) {
        bytes.clear();
        uint64_t data_size = static_cast<uint64_t> (data_bits);
        uint64_t parts = (size + (data_size - 1))/ data_size;

        for (uint64_t i = 0; i < parts; i++) {
            std::vector<uint8_t> encoded;
            if (!ReadBytes(in, block_bits, encoded)) {
                return false;
            }
            std::vector<uint8_t> decoded;
            if (!hamming::DecodeChunk(encoded, block_bits, decoded)) {
                return false;
            }
            for(uint8_t byte : decoded) {
                bytes.push_back(byte);
            }
        }
        bytes.resize(static_cast<size_t>(size));
        return true;
    }

    void WriteParams(std::ofstream& out, int block_bits, int data_bits) {
        std::vector<uint8_t> params;
        AppendNumber(params, block_bits, 2);
        AppendNumber(params, data_bits, 2);
        WriteSection(out, params, kParamsBlockBits, kParamsDataBits);
    }


    bool ReadParams(std::ifstream& in, int& block_bits, int& data_bits) {
        std::vector<uint8_t> params;
        if(!ReadSection(in, 4, kParamsBlockBits, kParamsDataBits, params)) {
            return false;
        }
        int position = 0;
        block_bits = static_cast<int>(ReadNumber(params, position, 2));
        data_bits = static_cast<int>(ReadNumber(params, position, 2));
        return hamming::IsValidBlock(block_bits, data_bits);
    }

    std::vector<uint8_t> StringToBytes(std::string name){
        std::vector<uint8_t> name_bytes;
        for (char symbol : name) {
        name_bytes.push_back(static_cast<uint8_t>(symbol));
        }
        return name_bytes;
    }

    std::string BytesToString (std::vector<uint8_t> name_bytes){
        std::string name;
        for (uint8_t byte : name_bytes) {
            name += static_cast<char>(byte);
        }
        return name;
    }

    void WriteFileHeader(std::ofstream& out, const std::string& name, uint64_t file_size, int block_bits, int data_bits){
        std::vector<uint8_t> header;
        AppendNumber(header, name.size(), 2);
        AppendNumber(header, file_size, 8);
        WriteSection(out, header, block_bits, data_bits);

        std::vector<uint8_t> name_bytes = StringToBytes(name);
        WriteSection(out, name_bytes, block_bits, data_bits);
    }

    bool ReadFileHeader(std::ifstream& in, int block_bits, int data_bits, std::string& name, uint64_t& file_size){
        std::vector<uint8_t> header;
        if(!ReadSection(in, kMetaSize, block_bits, data_bits, header)) {
            return false;
        }

        int position = 0;
        uint64_t name_size = ReadNumber(header, position, 2);
        file_size = ReadNumber(header, position, 8);

        std::vector<uint8_t> name_bytes;
        if (!ReadSection(in, name_size, block_bits, data_bits, name_bytes)) {
            return false;
        }

        name = BytesToString(name_bytes);
        return true;
    }

    void WriteFileData(std::ofstream& out, std::ifstream& source, int block_bits, int data_bits) {
        char symbol;
        std::vector<uint8_t> chunk;
        while (source.get(symbol)) {
            chunk.push_back(static_cast<uint8_t>(symbol));
            if (static_cast<int>(chunk.size()) == data_bits) {
                WriteBytes(out, hamming::EncodeChunk(chunk, block_bits, data_bits));
                chunk.clear();
            }
        }
        if (!chunk.empty()) {
            WriteChunk(out, chunk, block_bits, data_bits);
        }
    }

    bool ReadFileData(std::ifstream& in, std::ofstream& target, uint64_t file_size, int block_bits, int data_bits) {
        uint64_t count = file_size;
        while(count > 0) {
            std::vector<uint8_t> decoded;
            if (!ReadChunk(in, block_bits, data_bits, count, decoded)) {
                return false;
            }
            WriteBytes(target, decoded);
        }
        return true;
    }

    void SkipFileData(std::ifstream& in, uint64_t file_size, int block_bits, int data_bits) {
        uint64_t size = EncodedSize(file_size, block_bits, data_bits);
        in.seekg(static_cast<std::streamoff>(size), std::ios::cur);
    }

    bool CopyFileData(std::ifstream& in, std::ofstream& out, uint64_t file_size, int in_block_bits, int in_data_bits, int out_block_bits, int out_data_bits) {
        uint64_t count = file_size;
        std::vector<uint8_t> out_chunk;
        while (count > 0) {
            std::vector<uint8_t> decoded;
            if (!ReadChunk(in, in_block_bits, in_data_bits, count, decoded)) {
                return false;
            }
            for (uint8_t byte : decoded) {
                out_chunk.push_back(byte);
                if (static_cast<int>(out_chunk.size()) == out_data_bits) {
                    WriteChunk(out, out_chunk, out_block_bits, out_data_bits);
                    out_chunk.clear();
                }
            }
        }
        if (!out_chunk.empty()) {
            WriteChunk(out, out_chunk, out_block_bits, out_data_bits);
        }
        return true;
    }
}  // namespace storage