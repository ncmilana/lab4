// Слой L0 для lib/hamming.cpp: каждая функция файла проверяется по отдельности.
//
// Файл лабы подключается прямо в эту единицу трансляции, поэтому видны и те
// функции, которых нет в hamming.h. Программа probe_hamming не линкует
// hamarc_lib: иначе были бы дублирующиеся символы.

#include <cstdint>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "support.h"

#include "hamming.cpp"  // NOLINT(bugprone-suspicious-include)

namespace {

std::string Name(const std::string& function, const std::string& arguments) {
  return "функция " + function + "(" + arguments + ")";
}

std::string Pair(int block_bits, int data_bits) {
  return "block_bits=" + std::to_string(block_bits) + ", data_bits=" +
         std::to_string(data_bits);
}

ref::Bits LabEncodeBlock(const ref::Bits& data, int block_bits) {
  return hamming::EncodeBlock(data, block_bits);
}

}  // namespace

TEST(L0Hamming_CountParityBits, KnownTable) {
  // data_bits = 0 сюда приходит из IsValidBlock: там ноль отсекается раньше,
  // но саму функцию он вызывать не мешает, и возвращать она должна единицу.
  const std::vector<std::pair<int, int>> table = {
      {0, 1},
      {1, 2}, {2, 3}, {3, 3}, {4, 3}, {5, 4},  {6, 4},   {7, 4},
      {8, 4}, {11, 4}, {12, 5}, {26, 5}, {27, 6}, {57, 6}, {58, 7},
      {64, 7}, {120, 7}, {121, 8}, {247, 8}};
  for (std::uint64_t index = 0; index < table.size(); ++index) {
    const int data_bits = table[index].first;
    EXPECT_EQ(hamming::CountParityBits(data_bits), table[index].second)
        << Name("CountParityBits", std::to_string(data_bits))
        << " вернула неверное число контрольных бит";
  }
}

TEST(L0Hamming_CountParityBits, MatchesReference) {
  for (int data_bits = 1; data_bits <= 300; ++data_bits) {
    EXPECT_EQ(hamming::CountParityBits(data_bits), ref::ParityBitsFor(data_bits))
        << Name("CountParityBits", std::to_string(data_bits))
        << " разошлась с эталоном: длина блока должна быть "
        << ref::BlockBitsFor(data_bits);
  }
}

TEST(L0Hamming_IsValidBlock, MatchesReference) {
  for (int data_bits = 1; data_bits <= 200; ++data_bits) {
    const int right = ref::BlockBitsFor(data_bits);
    for (int block_bits = right - 4; block_bits <= right + 4; ++block_bits) {
      const bool expected = (block_bits == right);
      EXPECT_EQ(hamming::IsValidBlock(block_bits, data_bits), expected)
          << Name("IsValidBlock", Pair(block_bits, data_bits))
          << " вернула " << !expected << ", ожидалось " << expected
          << " (верная длина блока для " << data_bits << " бит данных — "
          << right << ")";
    }
  }
}

TEST(L0Hamming_IsValidBlock, RejectsEmptyData) {
  for (int block_bits = 0; block_bits <= 80; ++block_bits) {
    EXPECT_FALSE(hamming::IsValidBlock(block_bits, 0))
        << Name("IsValidBlock", Pair(block_bits, 0))
        << " приняла нулевое число бит данных";
    EXPECT_FALSE(hamming::IsValidBlock(block_bits, -3))
        << Name("IsValidBlock", Pair(block_bits, -3))
        << " приняла отрицательное число бит данных";
  }
}

// Позиция 0 в функцию никогда не передаётся: все циклы лабы начинаются с 1.
// Поэтому её значение не проверяется — это не поведение, а следствие формулы.
TEST(L0Hamming_IsParityPosition, MatchesPowersOfTwo) {
  for (int pos = 1; pos <= 1024; ++pos) {
    const bool expected = ref::IsPowerOfTwo(pos);
    EXPECT_EQ(hamming::IsParityPosition(pos), expected)
        << Name("IsParityPosition", std::to_string(pos)) << " вернула "
        << !expected << ", ожидалось " << expected << " (степень двойки — "
        << (expected ? "да" : "нет") << ")";
  }
}

TEST(L0Hamming_PlaceBits, PutsDataIntoNonParityPositions) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    // За концом данных лежат сторожевые значения: если PlaceBits прочитает
    // лишнее, они окажутся в блоке.
    ref::Bits data(static_cast<std::uint64_t>(data_bits) + 8, 200);
    for (int bit = 0; bit < data_bits; ++bit) {
      data[static_cast<std::uint64_t>(bit)] = static_cast<std::uint8_t>(bit + 1);
    }
    const ref::Bits block = hamming::PlaceBits(data, block_bits);
    ASSERT_EQ(block.size(), static_cast<std::uint64_t>(block_bits))
        << Name("PlaceBits", Pair(block_bits, data_bits))
        << " вернула блок неверной длины";
    ref::Bits expected(static_cast<std::uint64_t>(block_bits), 0);
    const std::vector<int> positions = ref::DataPositions(block_bits);
    for (std::uint64_t slot = 0; slot < positions.size(); ++slot) {
      expected[static_cast<std::uint64_t>(positions[slot])] =
          static_cast<std::uint8_t>(slot + 1);
    }
    EXPECT_TRUE(support::BlockEqual(block, expected, block_bits))
        << Name("PlaceBits", Pair(block_bits, data_bits))
        << " разложила данные не по тем позициям (в блоке на месте бита данных"
           " номер N должно стоять N+1, на контрольных местах — 0)";
  }
}

TEST(L0Hamming_SolveParityBit, ExhaustiveSmallBlock) {
  const int block_bits = 8;
  for (std::uint64_t word = 0; word < (1u << (block_bits - 1)); ++word) {
    ref::Bits block = support::WordBits(word, block_bits - 1);
    block.insert(block.begin(), static_cast<std::uint8_t>(word & 1));
    for (int mask = 1; mask < block_bits; mask *= 2) {
      int expected = 0;
      for (int pos = 1; pos < block_bits; ++pos) {
        if ((pos & mask) != 0) {
          expected ^= block[static_cast<std::uint64_t>(pos)];
        }
      }
      EXPECT_EQ(static_cast<int>(hamming::SolveParityBit(block, mask)), expected)
          << Name("SolveParityBit", "блок " + support::BitsText(block, 64) +
                                        ", parity_pos=" + std::to_string(mask))
          << " посчитала чётность не по тем позициям";
    }
  }
}

TEST(L0Hamming_SolveParityBit, IgnoresOverallParityBit) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    ref::Bits block(static_cast<std::uint64_t>(block_bits), 1);
    for (int mask = 1; mask < block_bits; mask *= 2) {
      block[0] = 0;
      const int without = hamming::SolveParityBit(block, mask);
      block[0] = 1;
      const int with = hamming::SolveParityBit(block, mask);
      EXPECT_EQ(without, with)
          << Name("SolveParityBit", Pair(block_bits, pairs[index].second) +
                                        ", parity_pos=" + std::to_string(mask))
          << " учитывает нулевую позицию блока, а не должна: её занимает общая"
             " чётность";
    }
  }
}

TEST(L0Hamming_SolveAllParity, ExhaustiveSmallBlock) {
  const int block_bits = 8;
  for (std::uint64_t word = 0; word < (1u << (block_bits - 1)); ++word) {
    ref::Bits block = support::WordBits(word, block_bits - 1);
    block.insert(block.begin(), 0);
    int expected = 0;
    for (int pos = 1; pos < block_bits; ++pos) {
      expected ^= block[static_cast<std::uint64_t>(pos)];
    }
    EXPECT_EQ(static_cast<int>(hamming::SolveAllParity(block)), expected)
        << Name("SolveAllParity", "блок " + support::BitsText(block, 64))
        << " вернула не общую чётность бит 1.." << block_bits - 1;
    block[0] = 1;
    EXPECT_EQ(static_cast<int>(hamming::SolveAllParity(block)), expected)
        << Name("SolveAllParity", "блок " + support::BitsText(block, 64))
        << " учитывает нулевую позицию блока, а не должна";
  }
}

TEST(L0Hamming_EncodeBlock, MatchesReference) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    const std::uint64_t total =
        data_bits < 12 ? (1ull << data_bits) : 4096ull;
    const std::vector<std::uint64_t> words = support::Pick(total, 4096, 64);
    for (std::uint64_t slot = 0; slot < words.size(); ++slot) {
      const ref::Bits data = support::WordBits(words[slot], data_bits);
      const ref::Bits block = LabEncodeBlock(data, block_bits);
      const ref::Bits expected = ref::EncodeBlock(data, block_bits);
      ASSERT_TRUE(support::BlockEqual(block, expected, block_bits))
          << Name("EncodeBlock", Pair(block_bits, data_bits))
          << " на данных " << support::BitsText(data, 80)
          << " выдала блок, не совпавший с эталоном";
    }
  }
}

TEST(L0Hamming_EncodeBlock, CodewordsAreFourApart) {
  const std::vector<std::pair<int, int>> pairs = {{8, 4}, {10, 5}, {11, 6}};
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    std::vector<ref::Bits> codewords;
    for (std::uint64_t word = 0; word < (1ull << data_bits); ++word) {
      codewords.push_back(LabEncodeBlock(support::WordBits(word, data_bits),
                                         block_bits));
    }
    for (std::uint64_t left = 0; left < codewords.size(); ++left) {
      for (std::uint64_t right = left + 1; right < codewords.size(); ++right) {
        int distance = 0;
        for (std::uint64_t pos = 0; pos < codewords[left].size(); ++pos) {
          distance += codewords[left][pos] != codewords[right][pos] ? 1 : 0;
        }
        ASSERT_GE(distance, 4)
            << Name("EncodeBlock", Pair(block_bits, data_bits))
            << " построила два кодовых слова на расстоянии " << distance
            << " (нужно не меньше 4, иначе одиночная ошибка неотличима от"
               " двойной): слова " << left << " и " << right;
      }
    }
  }
}

TEST(L0Hamming_SolveSyndrome, ZeroOnCleanBlock) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    const std::vector<std::uint64_t> words =
        support::Pick(data_bits < 10 ? (1ull << data_bits) : 256ull, 256, 16);
    for (std::uint64_t slot = 0; slot < words.size(); ++slot) {
      const ref::Bits block =
          LabEncodeBlock(support::WordBits(words[slot], data_bits), block_bits);
      EXPECT_EQ(hamming::SolveSyndrome(block), 0)
          << Name("SolveSyndrome", Pair(block_bits, data_bits))
          << " на целом блоке вернула не ноль";
    }
  }
}

TEST(L0Hamming_SolveSyndrome, PointsAtTheFlippedBit) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    const ref::Bits clean =
        LabEncodeBlock(support::WordBits(0x5A5A5A5Aull, data_bits), block_bits);
    for (int pos = 0; pos < block_bits; ++pos) {
      ref::Bits block = clean;
      block[static_cast<std::uint64_t>(pos)] ^= 1;
      const int expected = pos == 0 ? 0 : pos;
      EXPECT_EQ(hamming::SolveSyndrome(block), expected)
          << Name("SolveSyndrome", Pair(block_bits, data_bits))
          << " после переворота бита " << pos << " ("
          << support::PositionRole(pos, block_bits) << ") вернула неверный"
             " синдром: он должен быть равен номеру испорченной позиции";
    }
  }
}

TEST(L0Hamming_FixBlock, KeepsCleanBlock) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    const std::vector<std::uint64_t> words =
        support::Pick(data_bits < 10 ? (1ull << data_bits) : 256ull, 256, 16);
    for (std::uint64_t slot = 0; slot < words.size(); ++slot) {
      const ref::Bits clean =
          LabEncodeBlock(support::WordBits(words[slot], data_bits), block_bits);
      ref::Bits block = clean;
      ASSERT_TRUE(hamming::FixBlock(block))
          << Name("FixBlock", Pair(block_bits, data_bits))
          << " объявила целый блок испорченным";
      ASSERT_TRUE(support::BlockEqual(block, clean, block_bits))
          << Name("FixBlock", Pair(block_bits, data_bits))
          << " изменила целый блок";
    }
  }
}

TEST(L0Hamming_FixBlock, RepairsSingleError) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    const std::vector<std::uint64_t> words =
        support::Pick(data_bits < 8 ? (1ull << data_bits) : 64ull, 64, 4);
    for (std::uint64_t slot = 0; slot < words.size(); ++slot) {
      const ref::Bits clean =
          LabEncodeBlock(support::WordBits(words[slot], data_bits), block_bits);
      for (int pos = 0; pos < block_bits; ++pos) {
        ref::Bits block = clean;
        block[static_cast<std::uint64_t>(pos)] ^= 1;
        ASSERT_TRUE(hamming::FixBlock(block))
            << Name("FixBlock", Pair(block_bits, data_bits))
            << " не смогла исправить одиночную ошибку в позиции " << pos
            << " (" << support::PositionRole(pos, block_bits) << ")";
        ASSERT_TRUE(support::BlockEqual(block, clean, block_bits))
            << Name("FixBlock", Pair(block_bits, data_bits))
            << " после одиночной ошибки в позиции " << pos
            << " восстановила блок неверно";
      }
    }
  }
}

TEST(L0Hamming_FixBlock, ReportsDoubleError) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    const std::vector<std::uint64_t> words =
        support::Pick(data_bits < 6 ? (1ull << data_bits) : 8ull, 8, 2);
    for (std::uint64_t slot = 0; slot < words.size(); ++slot) {
      const ref::Bits clean =
          LabEncodeBlock(support::WordBits(words[slot], data_bits), block_bits);
      for (int left = 0; left < block_bits; ++left) {
        for (int right = left + 1; right < block_bits; ++right) {
          ref::Bits block = clean;
          block[static_cast<std::uint64_t>(left)] ^= 1;
          block[static_cast<std::uint64_t>(right)] ^= 1;
          const ref::Bits broken = block;
          ASSERT_FALSE(hamming::FixBlock(block))
              << Name("FixBlock", Pair(block_bits, data_bits))
              << " объявила исправимым блок с двумя ошибками, в позициях "
              << left << " и " << right << " ("
              << support::PositionRole(left, block_bits) << ", "
              << support::PositionRole(right, block_bits) << ")";
          ASSERT_TRUE(support::BlockEqual(block, broken, block_bits))
              << Name("FixBlock", Pair(block_bits, data_bits))
              << " правила блок, который признала неисправимым";
        }
      }
    }
  }
}

TEST(L0Hamming_ExtractBits, TakesNonParityPositions) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    ref::Bits block(static_cast<std::uint64_t>(block_bits), 0);
    for (int pos = 0; pos < block_bits; ++pos) {
      block[static_cast<std::uint64_t>(pos)] = static_cast<std::uint8_t>(pos);
    }
    const ref::Bits data = hamming::ExtractBits(block);
    const std::vector<int> positions = ref::DataPositions(block_bits);
    ASSERT_EQ(data.size(), static_cast<std::uint64_t>(data_bits))
        << Name("ExtractBits", Pair(block_bits, data_bits))
        << " вернула " << data.size() << " бит вместо " << data_bits;
    for (std::uint64_t slot = 0; slot < positions.size(); ++slot) {
      EXPECT_EQ(static_cast<int>(data[slot]), positions[slot])
          << Name("ExtractBits", Pair(block_bits, data_bits))
          << " взяла бит данных номер " << slot << " из позиции "
          << static_cast<int>(data[slot]) << ", а должна была из "
          << positions[slot];
    }
  }
}

TEST(L0Hamming_ExtractBits, InvertsPlaceBits) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    const std::vector<std::uint64_t> words =
        support::Pick(data_bits < 10 ? (1ull << data_bits) : 128ull, 128, 8);
    for (std::uint64_t slot = 0; slot < words.size(); ++slot) {
      const ref::Bits data = support::WordBits(words[slot], data_bits);
      const ref::Bits block = LabEncodeBlock(data, block_bits);
      EXPECT_EQ(hamming::ExtractBits(block), data)
          << Name("ExtractBits", Pair(block_bits, data_bits))
          << " не вернула то, что положила PlaceBits";
    }
  }
}

TEST(L0Hamming_BytesToBits, HighBitFirst) {
  for (std::uint64_t value = 0; value < 256; ++value) {
    const ref::Bytes bytes = {static_cast<std::uint8_t>(value)};
    const ref::Bits bits = hamming::BytesToBits(bytes);
    ASSERT_EQ(bits.size(), 8u)
        << Name("BytesToBits", "один байт") << " вернула " << bits.size()
        << " бит вместо 8";
    for (int shift = 0; shift < 8; ++shift) {
      const int expected = static_cast<int>((value >> (7 - shift)) & 1);
      EXPECT_EQ(static_cast<int>(bits[static_cast<std::uint64_t>(shift)]), expected)
          << Name("BytesToBits", support::Hex(static_cast<std::uint8_t>(value)))
          << " поставила на место " << shift << " неверный бит: порядок должен"
             " быть от старшего бита к младшему";
    }
  }
}

TEST(L0Hamming_BytesToBits, MatchesReference) {
  const ref::Bytes bytes = support::Pattern(64, 7);
  EXPECT_EQ(hamming::BytesToBits(bytes), ref::ToBits(bytes))
      << Name("BytesToBits", "64 байта") << " разошлась с эталоном";
  EXPECT_TRUE(hamming::BytesToBits(ref::Bytes()).empty())
      << Name("BytesToBits", "пусто") << " вернула непустой результат";
}

TEST(L0Hamming_BitsToBytes, HighBitFirst) {
  for (std::uint64_t value = 0; value < 256; ++value) {
    const ref::Bits bits = support::WordBits(value, 8);
    const ref::Bytes bytes = hamming::BitsToBytes(bits);
    ASSERT_EQ(bytes.size(), 1u)
        << Name("BitsToBytes", "8 бит") << " вернула " << bytes.size()
        << " байт вместо одного";
    EXPECT_EQ(static_cast<std::uint64_t>(bytes[0]), value)
        << Name("BitsToBytes", support::BitsText(bits, 8)) << " собрала байт "
        << support::Hex(bytes[0]) << ", ожидался "
        << support::Hex(static_cast<std::uint8_t>(value))
        << ": первый бит должен становиться старшим";
  }
}

TEST(L0Hamming_BitsToBytes, MatchesReferenceAndInvertsBytesToBits) {
  const ref::Bytes bytes = support::Pattern(96, 11);
  const ref::Bits bits = ref::ToBits(bytes);
  EXPECT_TRUE(support::BytesEqual(hamming::BitsToBytes(bits), bytes))
      << Name("BitsToBytes", "768 бит") << " не обратила BytesToBits";
  EXPECT_TRUE(hamming::BitsToBytes(ref::Bits()).empty())
      << Name("BitsToBytes", "пусто") << " вернула непустой результат";
}

TEST(L0Hamming_CutBits, TakesExactlyTheRequestedRange) {
  ref::Bits source(64, 0);
  for (std::uint64_t index = 0; index < source.size(); ++index) {
    source[index] = static_cast<std::uint8_t>(index);
  }
  for (std::uint64_t start = 0; start < 40; ++start) {
    for (std::uint64_t count = 0; count < 20; ++count) {
      const ref::Bits piece =
          hamming::CutBits(source, static_cast<int>(start),
                           static_cast<int>(count));
      ASSERT_EQ(piece.size(), count)
          << Name("CutBits", "start=" + std::to_string(start) + ", count=" +
                                 std::to_string(count))
          << " вернула " << piece.size() << " бит вместо " << count;
      for (std::uint64_t index = 0; index < count; ++index) {
        ASSERT_EQ(static_cast<std::uint64_t>(piece[index]), start + index)
            << Name("CutBits", "start=" + std::to_string(start) + ", count=" +
                                   std::to_string(count))
            << " взяла бит " << index << " не с той позиции";
      }
    }
  }
}

TEST(L0Hamming_AppendBits, KeepsWhatWasThere) {
  ref::Bits result = {9, 8, 7};
  const ref::Bits tail = {1, 2, 3, 4};
  hamming::AppendBits(result, tail);
  const ref::Bits expected = {9, 8, 7, 1, 2, 3, 4};
  EXPECT_EQ(result, expected)
      << Name("AppendBits", "хвост из 4 бит")
      << " должна дописывать в конец, ничего не трогая и не теряя";
  hamming::AppendBits(result, ref::Bits());
  EXPECT_EQ(result, expected)
      << Name("AppendBits", "пустой хвост") << " изменила результат";
}

TEST(L0Hamming_EncodeChunk, MatchesReference) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    const std::vector<ref::Bytes> inputs = {
        support::Repeat(0, static_cast<std::uint64_t>(data_bits)),
        support::Repeat(255, static_cast<std::uint64_t>(data_bits)),
        support::Repeat(0xAA, static_cast<std::uint64_t>(data_bits)),
        support::Pattern(static_cast<std::uint64_t>(data_bits), 3),
        support::Pattern(static_cast<std::uint64_t>(data_bits), 17)};
    for (std::uint64_t slot = 0; slot < inputs.size(); ++slot) {
      const ref::Bytes encoded =
          hamming::EncodeChunk(inputs[slot], block_bits, data_bits);
      ASSERT_EQ(encoded.size(), static_cast<std::uint64_t>(block_bits))
          << Name("EncodeChunk", Pair(block_bits, data_bits)) << " вернула "
          << encoded.size() << " байт вместо " << block_bits
          << ": кусок из data_bits байт становится block_bits байтами";
      ASSERT_TRUE(support::BytesEqual(
          encoded, ref::EncodeChunk(inputs[slot], block_bits, data_bits)))
          << Name("EncodeChunk", Pair(block_bits, data_bits))
          << " разошлась с эталоном на входе " << support::Describe(inputs[slot], 16);
    }
  }
}

TEST(L0Hamming_DecodeChunk, InvertsEncodeChunk) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    for (std::uint32_t seed = 0; seed < 4; ++seed) {
      const ref::Bytes chunk =
          support::Pattern(static_cast<std::uint64_t>(data_bits), seed + 1);
      const ref::Bytes encoded = ref::EncodeChunk(chunk, block_bits, data_bits);
      ref::Bytes decoded;
      ASSERT_TRUE(hamming::DecodeChunk(encoded, block_bits, decoded))
          << Name("DecodeChunk", Pair(block_bits, data_bits))
          << " объявила целый кусок испорченным";
      ASSERT_TRUE(support::BytesEqual(decoded, chunk))
          << Name("DecodeChunk", Pair(block_bits, data_bits))
          << " вернула не те данные";
    }
  }
}

TEST(L0Hamming_DecodeChunk, RepairsEverySingleBitError) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    const ref::Bytes chunk =
        support::Pattern(static_cast<std::uint64_t>(data_bits), 5);
    const ref::Bytes clean = ref::EncodeChunk(chunk, block_bits, data_bits);
    const std::vector<std::uint64_t> flips =
        support::Sweep(clean.size() * 8, 24);
    for (std::uint64_t slot = 0; slot < flips.size(); ++slot) {
      ref::Bytes encoded = clean;
      support::FlipBit(encoded, flips[slot]);
      ref::Bytes decoded;
      ASSERT_TRUE(hamming::DecodeChunk(encoded, block_bits, decoded))
          << Name("DecodeChunk", Pair(block_bits, data_bits))
          << " не справилась с одиночной ошибкой в бите " << flips[slot];
      ASSERT_TRUE(support::BytesEqual(decoded, chunk))
          << Name("DecodeChunk", Pair(block_bits, data_bits))
          << " после одиночной ошибки в бите " << flips[slot]
          << " вернула не те данные";
    }
  }
}

TEST(L0Hamming_DecodeChunk, ReportsTwoErrorsInOneBlock) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    const ref::Bytes chunk =
        support::Pattern(static_cast<std::uint64_t>(data_bits), 9);
    const ref::Bytes clean = ref::EncodeChunk(chunk, block_bits, data_bits);
    for (int part = 0; part < 8; ++part) {
      const std::uint64_t base =
          static_cast<std::uint64_t>(part) * static_cast<std::uint64_t>(block_bits);
      const std::vector<std::uint64_t> lefts =
          support::Pick(static_cast<std::uint64_t>(block_bits), 8, 3);
      for (std::uint64_t slot = 0; slot + 1 < lefts.size(); ++slot) {
        ref::Bytes encoded = clean;
        support::FlipBit(encoded, base + lefts[slot]);
        support::FlipBit(encoded, base + lefts[slot + 1]);
        ref::Bytes decoded;
        ASSERT_FALSE(hamming::DecodeChunk(encoded, block_bits, decoded))
            << Name("DecodeChunk", Pair(block_bits, data_bits))
            << " промолчала о двух ошибках в блоке " << part << " (биты "
            << lefts[slot] << " и " << lefts[slot + 1] << " блока)";
      }
    }
  }
}

// Тройная ошибка коду Хэмминга не по зубам, и исправить её правильно он не
// обязан. Но синдром при трёх ошибках равен XOR их позиций и может вылезти за
// длину блока — тогда FixBlock обязана сдаться, а не писать мимо буфера.
// Проверка заодно фиксирует сторожевое условие syndrome < block_bits.
TEST(L0Hamming_FixBlock, RefusesSyndromeOutsideBlock) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    const ref::Bits clean =
        LabEncodeBlock(support::WordBits(0x6C6C6C6Cull, data_bits), block_bits);
    for (int first = 1; first < block_bits; ++first) {
      for (int second = first + 1; second < block_bits; ++second) {
        for (int third = second + 1; third < block_bits; ++third) {
          const int syndrome = first ^ second ^ third;
          ref::Bits block = clean;
          block[static_cast<std::uint64_t>(first)] ^= 1;
          block[static_cast<std::uint64_t>(second)] ^= 1;
          block[static_cast<std::uint64_t>(third)] ^= 1;
          const ref::Bits broken = block;
          const bool fixed = hamming::FixBlock(block);
          ASSERT_EQ(fixed, syndrome < block_bits)
              << Name("FixBlock", Pair(block_bits, data_bits))
              << " при трёх ошибках в позициях " << first << ", " << second
              << ", " << third << " (синдром " << syndrome << ") вернула "
              << fixed << ": синдром за пределами блока обязан давать false,"
                          " иначе block[syndrome] пишет мимо буфера";
          if (!fixed) {
            ASSERT_TRUE(support::BlockEqual(block, broken, block_bits))
                << Name("FixBlock", Pair(block_bits, data_bits))
                << " правила блок, который признала неисправимым";
          }
        }
      }
    }
  }
}
