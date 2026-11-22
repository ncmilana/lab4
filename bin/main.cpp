#include <iostream>

#include "parser.h"
#include "core_logic.h"

int main(int argc, char** argv) {
  parser::Options options;
  if (!parser::ParseArgs(argc, argv, options)) {
    std::cerr << "Invalid arguments" << std::endl;
    return 1;
  }
  if (!core_logic::Run(options)) {
    std::cerr << "Operation failed" << std::endl;
    return 1;
  }
  return 0;
}