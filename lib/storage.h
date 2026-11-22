#pragma once

#include <cstdint>
#include <fstream>
#include <string>

namespace storage {

void WriteParams(std::ofstream& out, int block_bits, int data_bits);

bool ReadParams(std::ifstream& in, int& block_bits, int& data_bits);

void WriteFileHeader(std::ofstream& out, const std::string& name, uint64_t file_size, int block_bits, int data_bits);

bool ReadFileHeader(std::ifstream& in, int block_bits, int data_bits, std::string& name, uint64_t& file_size);

void WriteFileData(std::ofstream& out, std::ifstream& source, int block_bits, int data_bits);

bool ReadFileData(std::ifstream& in, std::ofstream& target, uint64_t file_size, int block_bits, int data_bits);

void SkipFileData(std::ifstream& in, uint64_t file_size, int block_bits, int data_bits);

bool CopyFileData(std::ifstream& in, std::ofstream& out, uint64_t file_size, int in_block_bits, int in_data_bits, int out_block_bits, int out_data_bits);

}  // namespace storage
