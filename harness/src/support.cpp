#include "support.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <ios>
#include <string>
#include <utility>
#include <vector>

#ifndef _WIN32
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace support {

namespace {

struct Hint {
  const char* prefix;
  const char* text;
};

// Порядок важен: более длинные префиксы идут первыми.
const Hint kHints[] = {
    {"L0Hamming", "lib/hamming.cpp, сломанная функция названа выше"},
    {"L0Storage", "lib/storage.cpp, сломанная функция названа выше"},
    {"L0Parser", "lib/parser.cpp, сломанная функция названа выше"},
    {"L0Core", "lib/core_logic.cpp, сломанная функция названа выше"},
    {"L1Hamming", "lib/hamming.cpp (кодек целиком: EncodeBlock, FixBlock, "
                  "ExtractBits, EncodeChunk, DecodeChunk)"},
    {"L2Storage", "lib/storage.cpp (секции, параметры, заголовок файла, "
                  "данные файла, SkipFileData, CopyFileData)"},
    {"L3Parser", "lib/parser.cpp (разбор аргументов целиком)"},
    {"L4Operations", "lib/core_logic.cpp (Create, List, Extract, Append, "
                     "Delete, Concatenate, Run)"},
    {"L5Cli", "bin/main.cpp (коды возврата и вывод) либо весь lib/"},
};

std::string ReadWholeFile(const std::filesystem::path& path) {
  std::ifstream input(path, std::ios::binary);
  std::string text;
  char buffer[4096];
  while (input.read(buffer, sizeof(buffer)) || input.gcount() > 0) {
    text.append(buffer, static_cast<std::uint64_t>(input.gcount()));
  }
  return text;
}

std::string Quote(const std::string& text) { return "\"" + text + "\""; }

std::uint64_t GetPid() {
#ifdef _WIN32
  return 0;
#else
  return static_cast<std::uint64_t>(getpid());
#endif
}

}  // namespace

std::string HintFor(const std::string& test_suite_name) {
  for (std::uint64_t index = 0; index < sizeof(kHints) / sizeof(kHints[0]); ++index) {
    const std::string prefix = kHints[index].prefix;
    if (test_suite_name.compare(0, prefix.size(), prefix) == 0) {
      return kHints[index].text;
    }
  }
  return "";
}

bool FastMode() {
  const char* value = std::getenv("HAMARC_TEST_BUDGET");
  return value != nullptr && std::string(value) == "fast";
}

std::vector<std::uint64_t> Sweep(std::uint64_t total, std::uint64_t fast_samples) {
  std::vector<std::uint64_t> result;
  if (total == 0) {
    return result;
  }
  if (!FastMode() || total <= fast_samples) {
    for (std::uint64_t index = 0; index < total; ++index) {
      result.push_back(index);
    }
    return result;
  }
  for (std::uint64_t index = 0; index < fast_samples; ++index) {
    result.push_back(index * total / fast_samples);
  }
  return result;
}

std::vector<std::uint64_t> Pick(std::uint64_t total, std::uint64_t full_samples,
                                std::uint64_t fast_samples) {
  const std::uint64_t samples = FastMode() ? fast_samples : full_samples;
  std::vector<std::uint64_t> result;
  if (total == 0) {
    return result;
  }
  if (total <= samples) {
    for (std::uint64_t index = 0; index < total; ++index) {
      result.push_back(index);
    }
    return result;
  }
  for (std::uint64_t index = 0; index < samples; ++index) {
    result.push_back(index * total / samples);
  }
  return result;
}

std::uint64_t Scale(std::uint64_t full_value, std::uint64_t fast_value) {
  return FastMode() ? fast_value : full_value;
}

std::vector<std::pair<int, int>> SmallPairs() {
  return {{4, 1}, {6, 2}, {7, 3}, {8, 4}, {10, 5}, {11, 6},
          {12, 7}, {13, 8}, {14, 9}, {15, 10}, {16, 11}};
}

std::vector<std::pair<int, int>> AllPairs() {
  std::vector<std::pair<int, int>> pairs = SmallPairs();
  pairs.push_back({18, 12});
  pairs.push_back({21, 15});
  pairs.push_back({32, 26});
  pairs.push_back({39, 32});
  pairs.push_back({64, 57});
  pairs.push_back({72, 64});
  return pairs;
}

ref::Bytes Pattern(std::uint64_t size, std::uint32_t seed) {
  ref::Bytes bytes(size, 0);
  std::uint32_t state = seed * 2654435761u + 1013904223u;
  for (std::uint64_t index = 0; index < size; ++index) {
    state = state * 1664525u + 1013904223u;
    bytes[index] = static_cast<std::uint8_t>((state >> 16) & 0xFFu);
  }
  return bytes;
}

ref::Bytes Repeat(std::uint8_t byte, std::uint64_t size) {
  return ref::Bytes(size, byte);
}

ref::Bytes AllByteValues() {
  ref::Bytes bytes(256, 0);
  for (std::uint64_t index = 0; index < 256; ++index) {
    bytes[index] = static_cast<std::uint8_t>(index);
  }
  return bytes;
}

ref::Bits WordBits(std::uint64_t word, int data_bits) {
  ref::Bits bits;
  for (int index = data_bits - 1; index >= 0; --index) {
    bits.push_back(static_cast<std::uint8_t>((word >> index) & 1));
  }
  return bits;
}

void FlipBit(ref::Bytes& bytes, std::uint64_t bit_index) {
  bytes[bit_index / 8] ^= static_cast<std::uint8_t>(1u << (7 - bit_index % 8));
}

void FlipBitInFile(const std::filesystem::path& path, std::uint64_t bit_index) {
  ref::Bytes bytes = ReadFile(path);
  FlipBit(bytes, bit_index);
  WriteFile(path, bytes);
}

void WriteFile(const std::filesystem::path& path, const ref::Bytes& bytes) {
  std::ofstream output(path, std::ios::binary | std::ios::trunc);
  if (!bytes.empty()) {
    output.write(reinterpret_cast<const char*>(bytes.data()),
                 static_cast<std::streamsize>(bytes.size()));
  }
}

void WriteText(const std::filesystem::path& path, const std::string& text) {
  WriteFile(path, ref::FromString(text));
}

ref::Bytes ReadFile(const std::filesystem::path& path) {
  std::ifstream input(path, std::ios::binary);
  ref::Bytes bytes;
  char buffer[4096];
  while (input.read(buffer, sizeof(buffer)) || input.gcount() > 0) {
    for (std::int64_t index = 0; index < input.gcount(); ++index) {
      bytes.push_back(static_cast<std::uint8_t>(buffer[index]));
    }
  }
  return bytes;
}

std::string Hex(std::uint8_t byte) {
  const char* digits = "0123456789abcdef";
  std::string text = "0x";
  text += digits[byte >> 4];
  text += digits[byte & 0x0Fu];
  return text;
}

std::string Describe(const ref::Bytes& bytes, std::uint64_t limit) {
  const char* digits = "0123456789abcdef";
  std::string text;
  for (std::uint64_t index = 0; index < bytes.size() && index < limit; ++index) {
    text += digits[bytes[index] >> 4];
    text += digits[bytes[index] & 0x0Fu];
    text += ' ';
  }
  if (bytes.size() > limit) {
    text += "...";
  }
  return text;
}

std::string BitsText(const ref::Bits& bits, std::uint64_t limit) {
  std::string text;
  for (std::uint64_t index = 0; index < bits.size() && index < limit; ++index) {
    text += static_cast<char>('0' + (bits[index] > 9 ? 9 : bits[index]));
  }
  if (bits.size() > limit) {
    text += "...";
  }
  return text;
}

std::string PositionRole(int position, int block_bits) {
  if (position == 0) {
    return "общая чётность";
  }
  const std::vector<int> positions = ref::DataPositions(block_bits);
  for (std::uint64_t index = 0; index < positions.size(); ++index) {
    if (positions[index] == position) {
      return "данные, бит " + std::to_string(index);
    }
  }
  return "паритет Хэмминга";
}

::testing::AssertionResult BytesEqual(const ref::Bytes& actual,
                                      const ref::Bytes& expected) {
  if (actual == expected) {
    return ::testing::AssertionSuccess();
  }
  ::testing::AssertionResult failure = ::testing::AssertionFailure();
  if (actual.size() != expected.size()) {
    failure << "размер " << actual.size() << ", ожидался " << expected.size() << "; ";
  }
  std::uint64_t first = 0;
  while (first < actual.size() && first < expected.size() &&
         actual[first] == expected[first]) {
    ++first;
  }
  failure << "первое расхождение в байте " << first;
  if (first < actual.size() && first < expected.size()) {
    failure << ": получено " << Hex(actual[first]) << ", ожидалось "
            << Hex(expected[first]);
  }
  const std::uint64_t from = first > 8 ? first - 8 : 0;
  const ref::Bytes actual_tail(
      actual.begin() + static_cast<std::int64_t>(std::min<std::uint64_t>(from, actual.size())),
      actual.end());
  const ref::Bytes expected_tail(
      expected.begin() + static_cast<std::int64_t>(std::min<std::uint64_t>(from, expected.size())),
      expected.end());
  failure << "\n  получено : " << Describe(actual_tail, 24)
          << "\n  ожидалось: " << Describe(expected_tail, 24);
  return failure;
}

::testing::AssertionResult BlockEqual(const ref::Bits& actual,
                                      const ref::Bits& expected, int block_bits) {
  if (actual == expected) {
    return ::testing::AssertionSuccess();
  }
  ::testing::AssertionResult failure = ::testing::AssertionFailure();
  failure << "блок при block_bits=" << block_bits << " не совпал с эталоном";
  if (actual.size() != expected.size()) {
    failure << ": длина " << actual.size() << " вместо " << expected.size();
    return failure;
  }
  std::vector<int> wrong;
  for (std::uint64_t index = 0; index < actual.size(); ++index) {
    if (actual[index] != expected[index]) {
      wrong.push_back(static_cast<int>(index));
    }
  }
  failure << "\n  разошлись " << wrong.size() << " бит(ов) из " << actual.size()
          << ":";
  for (std::uint64_t index = 0; index < wrong.size() && index < 12; ++index) {
    failure << "\n    позиция " << wrong[index] << " — "
            << PositionRole(wrong[index], block_bits) << ": получено "
            << static_cast<int>(actual[static_cast<std::uint64_t>(wrong[index])])
            << ", ожидалось "
            << static_cast<int>(expected[static_cast<std::uint64_t>(wrong[index])]);
  }
  if (wrong.size() > 12) {
    failure << "\n    ...";
  }
  bool only_checks = true;
  for (std::uint64_t index = 0; index < wrong.size(); ++index) {
    if (PositionRole(wrong[index], block_bits).rfind("данные", 0) == 0) {
      only_checks = false;
    }
  }
  if (only_checks) {
    failure << "\n  биты данных на местах, разошлись только контрольные: смотри"
               " SolveParityBit, SolveAllParity и последнюю строку EncodeBlock";
  } else {
    failure << "\n  данные лежат не в своих позициях: смотри IsParityPosition"
               " и PlaceBits";
  }
  failure << "\n  получено : " << BitsText(actual, 80)
          << "\n  ожидалось: " << BitsText(expected, 80);
  return failure;
}

RunResult Run(const std::vector<std::string>& args,
              const std::filesystem::path& work_dir) {
  RunResult result;
  const std::filesystem::path out_path = work_dir / ".stdout";
  const std::filesystem::path err_path = work_dir / ".stderr";
  std::string command = "cd " + Quote(work_dir.string());
  for (std::uint64_t index = 0; index < args.size(); ++index) {
    command += (index == 0 ? " && " : " ");
    command += Quote(args[index]);
  }
  command += " >" + Quote(out_path.string()) + " 2>" + Quote(err_path.string());
  result.command = command;
  const int status = std::system(command.c_str());
#ifdef _WIN32
  result.exited_normally = status >= 0 && status < 256;
  result.code = status;
#else
  result.exited_normally = WIFEXITED(status);
  result.code = result.exited_normally ? WEXITSTATUS(status) : -1;
#endif
  result.out = ReadWholeFile(out_path);
  result.err = ReadWholeFile(err_path);
  std::error_code ignored;
  std::filesystem::remove(out_path, ignored);
  std::filesystem::remove(err_path, ignored);
  return result;
}

void TempTest::SetUp() {
  const ::testing::TestInfo* info =
      ::testing::UnitTest::GetInstance()->current_test_info();
  // В имени есть pid: несколько прогонов могут идти параллельно (ctest -j,
  // мутационный скрипт), делить временные папки им нельзя.
  dir_ = std::filesystem::temp_directory_path() /
         (std::string("hamarc_t_") + std::to_string(GetPid()) + "_" +
          info->test_suite_name() + "_" + info->name());
  std::error_code ignored;
  std::filesystem::remove_all(dir_, ignored);
  std::filesystem::create_directories(dir_);
  previous_ = std::filesystem::current_path();
  std::filesystem::current_path(dir_);
}

void TempTest::TearDown() {
  std::error_code ignored;
  std::filesystem::current_path(previous_, ignored);
  std::filesystem::remove_all(dir_, ignored);
}

}  // namespace support
