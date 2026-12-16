#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "reference.h"

namespace support {

// Куда смотреть, если упал тест из этого набора. Пустая строка — набор
// неизвестен.
std::string HintFor(const std::string& test_suite_name);

// HAMARC_TEST_BUDGET=fast прореживает переборы: те же тесты и ассерции, но
// меньше точек. Нужен мутационному скрипту; человеку нужен полный режим.
bool FastMode();

// Точки перебора: в полном режиме все, в быстром — равномерная выборка.
std::vector<std::uint64_t> Sweep(std::uint64_t total, std::uint64_t fast_samples);

// То же, но и в полном режиме берётся не больше full_samples точек: нужно там,
// где полный перебор стоит слишком дорого.
std::vector<std::uint64_t> Pick(std::uint64_t total, std::uint64_t full_samples,
                                std::uint64_t fast_samples);

std::uint64_t Scale(std::uint64_t full_value, std::uint64_t fast_value);

// Пары (block_bits, data_bits), на которых гоняются переборы.
std::vector<std::pair<int, int>> SmallPairs();
std::vector<std::pair<int, int>> AllPairs();

ref::Bytes Pattern(std::uint64_t size, std::uint32_t seed);
ref::Bytes Repeat(std::uint8_t byte, std::uint64_t size);
ref::Bytes AllByteValues();

// Биты по одному в байте: 0/1. Номер data_word раскладывается в data_bits бит.
ref::Bits WordBits(std::uint64_t word, int data_bits);

void FlipBit(ref::Bytes& bytes, std::uint64_t bit_index);
void FlipBitInFile(const std::filesystem::path& path, std::uint64_t bit_index);

void WriteFile(const std::filesystem::path& path, const ref::Bytes& bytes);
void WriteText(const std::filesystem::path& path, const std::string& text);
ref::Bytes ReadFile(const std::filesystem::path& path);

std::string Hex(std::uint8_t byte);
std::string Describe(const ref::Bytes& bytes, std::uint64_t limit);
std::string BitsText(const ref::Bits& bits, std::uint64_t limit);
std::string PositionRole(int position, int block_bits);

::testing::AssertionResult BytesEqual(const ref::Bytes& actual,
                                      const ref::Bytes& expected);

// Для одного блока кодека: называет разошедшиеся позиции и их роль — данные,
// паритет Хэмминга или общая чётность.
::testing::AssertionResult BlockEqual(const ref::Bits& actual,
                                      const ref::Bits& expected, int block_bits);

struct RunResult {
  bool exited_normally = false;
  int code = -1;
  std::string out;
  std::string err;
  std::string command;
};

RunResult Run(const std::vector<std::string>& args,
              const std::filesystem::path& work_dir);

// Своя пустая временная папка на каждый тест; на время теста она же рабочая.
class TempTest : public ::testing::Test {
 protected:
  void SetUp() override;
  void TearDown() override;

  std::filesystem::path dir_;

 private:
  std::filesystem::path previous_;
};

}  // namespace support
