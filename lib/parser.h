#pragma once

#include <string>
#include <vector>

namespace parser {
  struct Options {
  bool is_create_ = false;
  bool is_list_ = false;
  bool is_extract_ = false;
  bool is_append_ = false;
  bool is_delete_ = false;
  bool is_concatenate_ = false;

  std::string archive_name_;
  std::vector<std::string> file_names_;

  int block_bits_ = 72;
  int data_bits_ = 64;
};

bool ParseArgs(int argc, char** argv, Options& options);

}  // namespace parser
