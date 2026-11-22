#include "core_logic.h"
#include <string>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <cstdio>
#include <cstdint>
#include <vector>
#include "storage.h"
#include "parser.h"
namespace core_logic {
    bool IsInList(const std::vector<std::string>& names, const std::string& name) {
      for (const std::string& current : names) {
        if (current == name) {
          return true;
        }
      }
      return false;
    }

    bool AddFile(std::ofstream& out, const std::string& path, int block_bits, int data_bits) {
        std::ifstream source(path, std::ios::binary);
        if (!source) {
            return false;
        }

        uint64_t file_size = std::filesystem::file_size(path);
        std::string name = std::filesystem::path(path).filename().string();

        storage::WriteFileHeader(out, name, file_size, block_bits, data_bits);
        storage::WriteFileData(out, source, block_bits, data_bits);
        return true;
    }

    bool Create(const parser::Options& options) {
        std::ofstream out(options.archive_name_, std::ios::binary);
        if (!out) {
            return false;
        }
        storage::WriteParams(out, options.block_bits_, options.data_bits_);
        for (const std::string& path : options.file_names_) {
            if (!AddFile(out, path, options.block_bits_, options.data_bits_)) {
                return false;
            }
        }
        return true;
    }

    bool ShouldExtract(const std::string& name, const std::vector<std::string>& file_names) {
        return file_names.empty() || IsInList(file_names, name);
    }

    bool ExtractFile(std::ifstream& in, const std::string& name, uint64_t file_size, int block_bits, int data_bits) {
        std::ofstream target(name, std::ios::binary);
        if (!target) {
            return false;
        }
        return storage::ReadFileData(in, target, file_size, block_bits, data_bits);
    }

    bool Extract(const parser::Options& options) {
        std::ifstream in(options.archive_name_, std::ios::binary);
        if (!in) {
            return false;
        }
        int block_bits = 0;
        int data_bits = 0;
        if (!storage::ReadParams(in, block_bits, data_bits)) {
            return false;
        }
        while (in.peek() != EOF) {
            std::string name;
            uint64_t file_size = 0;
            if (!storage::ReadFileHeader(in, block_bits, data_bits, name, file_size)) {
                return false;
            }
            if(ShouldExtract(name, options.file_names_)) {
                if(!ExtractFile(in, name, file_size, block_bits, data_bits)) {
                    return false;
                }
            } else {
                storage::SkipFileData(in, file_size, block_bits, data_bits);
            }
        }
        return true;
    }

    bool List(const parser::Options& options) {
      std::ifstream in(options.archive_name_, std::ios::binary);
      if (!in) {
        return false;
      }
      int block_bits = 0;
      int data_bits = 0;
      if (!storage::ReadParams(in, block_bits, data_bits)) {
        return false;
      }
      while (in.peek() != EOF) {
        std::string name;
        uint64_t file_size = 0;
        if (!storage::ReadFileHeader(in, block_bits, data_bits, name, file_size)) {
          return false;
        }
        std::cout << name << std::endl;
        storage::SkipFileData(in, file_size, block_bits, data_bits);
      }
      return true;
    }

    bool Append(const parser::Options& options) {
      int block_bits = 0;
      int data_bits = 0;
      {
        std::ifstream in(options.archive_name_, std::ios::binary);
        if (!in) {
        return false;
        }
        if (!storage::ReadParams(in, block_bits, data_bits)) {
          return false;
        }
      }
      std::ofstream out(options.archive_name_, std::ios::binary | std::ios::app);
      if (!out) {
        return false;
      }
      for (const std::string& path : options.file_names_) {
        if (!AddFile(out, path, block_bits, data_bits)) {
          return false;
        }
      }
      return true;
    }

    bool CopyFiles(std::ifstream& in, int in_block_bits, int in_data_bits,
                    std::ofstream& out, int out_block_bits, int out_data_bits,
                    const std::vector<std::string>& skip_names) {
        while (in.peek() != EOF) {
            std::string name;
            uint64_t file_size = 0;
            if (!storage::ReadFileHeader(in, in_block_bits, in_data_bits, name, file_size)) {
                return false;
            }
            if (IsInList(skip_names, name)) {
                storage::SkipFileData(in, file_size, in_block_bits, in_data_bits);
                continue;
            }
            storage::WriteFileHeader(out, name, file_size, out_block_bits, out_data_bits);
            if (!storage::CopyFileData(in, out, file_size, in_block_bits, in_data_bits, out_block_bits, out_data_bits)) {
                return false;
            }
        }
        return true;
    }

    bool Delete(const parser::Options& options) {
        std::string temp_name = options.archive_name_ + ".tmp";
        {
            std::ifstream in(options.archive_name_, std::ios::binary);
            int block_bits = 0;
            int data_bits = 0;
            if (!in || !storage::ReadParams(in, block_bits, data_bits)) {
                return false;
            }
            std::ofstream out(temp_name, std::ios::binary);
            if (!out) {
                return false;
            }
            storage::WriteParams(out, block_bits, data_bits);
            if (!CopyFiles(in, block_bits, data_bits, out, block_bits, data_bits, options.file_names_)) {
                return false;
            }
        }
        std::filesystem::rename(temp_name, options.archive_name_);
        return true;
    }

    bool AppendArchive(std::ofstream& out, const std::string& source_name, int out_block_bits, int out_data_bits) {
        std::ifstream in(source_name, std::ios::binary);
        int block_bits = 0;
        int data_bits = 0;
        if (!in || !storage::ReadParams(in, block_bits, data_bits)) {
            return false;
        }
        return CopyFiles(in, block_bits, data_bits, out, out_block_bits, out_data_bits, {});
    }

    bool Concatenate(const parser::Options& options) {
        std::ofstream out(options.archive_name_, std::ios::binary);
        if (!out) {
            return false;
        }
        storage::WriteParams(out, options.block_bits_, options.data_bits_);
        for (const std::string& source_name : options.file_names_) {
            if (!AppendArchive(out, source_name, options.block_bits_, options.data_bits_)) {
                return false;
            }
        }
        return true;
    }

  bool Run(const parser::Options& options) {
      if (options.is_create_) {
          return Create(options);
      }
      if (options.is_extract_) {
          return Extract(options);
      }
      if (options.is_list_) {
          return List(options);
      }
      if (options.is_append_) {
          return Append(options);
      }
      if (options.is_delete_) {
          return Delete(options);
      }
      if (options.is_concatenate_) {
          return Concatenate(options);
      }
      return false;
  }
}  // namespace core_logic