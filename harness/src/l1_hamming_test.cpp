// Слой L1: кодек Хэмминга целиком, через заголовок hamming.h и библиотеку
// hamarc_lib. Здесь проверяются свойства кода, а не отдельные помощники:
// совпадение байтов с эталоном, исправление любой одиночной ошибки и
// обнаружение любой двойной.

#include <cstdint>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "hamming.h"
#include "support.h"

namespace {

std::string Pair(int block_bits, int data_bits) {
  return "block_bits=" + std::to_string(block_bits) + ", data_bits=" +
         std::to_string(data_bits);
}

}  // namespace

TEST(L1Hamming, ValidPairsOnly) {
  for (int data_bits = 1; data_bits <= 100; ++data_bits) {
    const int right = ref::BlockBitsFor(data_bits);
    EXPECT_TRUE(hamming::IsValidBlock(right, data_bits))
        << "hamming::IsValidBlock отвергла верную пару " << Pair(right, data_bits);
    EXPECT_FALSE(hamming::IsValidBlock(right + 1, data_bits))
        << "hamming::IsValidBlock приняла пару " << Pair(right + 1, data_bits)
        << ", в которой длина блока на единицу больше нужной";
    EXPECT_FALSE(hamming::IsValidBlock(right - 1, data_bits))
        << "hamming::IsValidBlock приняла пару " << Pair(right - 1, data_bits)
        << ", в которой длина блока на единицу меньше нужной";
  }
}

TEST(L1Hamming, EncodeBlockMatchesReference) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    const std::uint64_t total = data_bits < 10 ? (1ull << data_bits) : 512ull;
    const std::vector<std::uint64_t> words = support::Pick(total, 512, 32);
    for (std::uint64_t slot = 0; slot < words.size(); ++slot) {
      const ref::Bits data = support::WordBits(words[slot], data_bits);
      ASSERT_TRUE(support::BlockEqual(hamming::EncodeBlock(data, block_bits),
                                      ref::EncodeBlock(data, block_bits),
                                      block_bits))
          << "hamming::EncodeBlock при " << Pair(block_bits, data_bits)
          << " построила не тот блок";
    }
  }
}

TEST(L1Hamming, SingleErrorAlwaysFixed) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    const std::vector<std::uint64_t> words =
        support::Pick(data_bits < 8 ? (1ull << data_bits) : 32ull, 32, 4);
    for (std::uint64_t slot = 0; slot < words.size(); ++slot) {
      const ref::Bits data = support::WordBits(words[slot], data_bits);
      const ref::Bits clean = hamming::EncodeBlock(data, block_bits);
      for (int pos = 0; pos < block_bits; ++pos) {
        ref::Bits block = clean;
        block[static_cast<std::uint64_t>(pos)] ^= 1;
        ASSERT_TRUE(hamming::FixBlock(block))
            << "hamming::FixBlock при " << Pair(block_bits, data_bits)
            << " не исправила одиночную ошибку в позиции " << pos << " ("
            << support::PositionRole(pos, block_bits) << ")";
        ASSERT_EQ(hamming::ExtractBits(block), data)
            << "после исправления одиночной ошибки в позиции " << pos
            << " hamming::ExtractBits вернула не те данные при "
            << Pair(block_bits, data_bits);
      }
    }
  }
}

TEST(L1Hamming, DoubleErrorAlwaysReported) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    const ref::Bits data = support::WordBits(0x2D2D2D2Dull, data_bits);
    const ref::Bits clean = hamming::EncodeBlock(data, block_bits);
    for (int left = 0; left < block_bits; ++left) {
      for (int right = left + 1; right < block_bits; ++right) {
        ref::Bits block = clean;
        block[static_cast<std::uint64_t>(left)] ^= 1;
        block[static_cast<std::uint64_t>(right)] ^= 1;
        ASSERT_FALSE(hamming::FixBlock(block))
            << "hamming::FixBlock при " << Pair(block_bits, data_bits)
            << " объявила исправимым блок с двумя ошибками, в позициях " << left
            << " и " << right;
      }
    }
  }
}

TEST(L1Hamming, ChunkMatchesReference) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    for (std::uint32_t seed = 1; seed <= 6; ++seed) {
      const ref::Bytes chunk =
          support::Pattern(static_cast<std::uint64_t>(data_bits), seed);
      const ref::Bytes encoded =
          hamming::EncodeChunk(chunk, block_bits, data_bits);
      ASSERT_TRUE(support::BytesEqual(
          encoded, ref::EncodeChunk(chunk, block_bits, data_bits)))
          << "hamming::EncodeChunk при " << Pair(block_bits, data_bits)
          << " выдала не те байты";
      ref::Bytes decoded;
      ASSERT_TRUE(hamming::DecodeChunk(encoded, block_bits, decoded))
          << "hamming::DecodeChunk при " << Pair(block_bits, data_bits)
          << " объявила целый кусок испорченным";
      ASSERT_TRUE(support::BytesEqual(decoded, chunk))
          << "hamming::DecodeChunk при " << Pair(block_bits, data_bits)
          << " вернула не те данные";
    }
  }
}

TEST(L1Hamming, ChunkSurvivesOneErrorInEveryBlock) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    const ref::Bytes chunk =
        support::Pattern(static_cast<std::uint64_t>(data_bits), 23);
    const ref::Bytes clean = hamming::EncodeChunk(chunk, block_bits, data_bits);
    const std::vector<std::uint64_t> shifts =
        support::Pick(static_cast<std::uint64_t>(block_bits), 8, 3);
    for (std::uint64_t slot = 0; slot < shifts.size(); ++slot) {
      // Ровно одна ошибка в каждом из восьми блоков куска: по отдельности
      // исправима любая из них.
      ref::Bytes encoded = clean;
      for (int part = 0; part < 8; ++part) {
        support::FlipBit(encoded, static_cast<std::uint64_t>(part) *
                                          static_cast<std::uint64_t>(block_bits) +
                                      shifts[slot]);
      }
      ref::Bytes decoded;
      ASSERT_TRUE(hamming::DecodeChunk(encoded, block_bits, decoded))
          << "hamming::DecodeChunk при " << Pair(block_bits, data_bits)
          << " не справилась с одной ошибкой в каждом блоке (сдвиг "
          << shifts[slot] << ")";
      ASSERT_TRUE(support::BytesEqual(decoded, chunk))
          << "hamming::DecodeChunk при " << Pair(block_bits, data_bits)
          << " восстановила данные неверно (сдвиг " << shifts[slot] << ")";
    }
  }
}

TEST(L1Hamming, ChunkReportsTwoErrorsInOneBlock) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    const ref::Bytes chunk =
        support::Pattern(static_cast<std::uint64_t>(data_bits), 37);
    const ref::Bytes clean = hamming::EncodeChunk(chunk, block_bits, data_bits);
    for (int part = 0; part < 8; ++part) {
      const std::vector<std::uint64_t> positions =
          support::Pick(static_cast<std::uint64_t>(block_bits), 6, 2);
      for (std::uint64_t slot = 0; slot + 1 < positions.size(); ++slot) {
        ref::Bytes encoded = clean;
        const std::uint64_t base = static_cast<std::uint64_t>(part) *
                                   static_cast<std::uint64_t>(block_bits);
        support::FlipBit(encoded, base + positions[slot]);
        support::FlipBit(encoded, base + positions[slot + 1]);
        ref::Bytes decoded;
        ASSERT_FALSE(hamming::DecodeChunk(encoded, block_bits, decoded))
            << "hamming::DecodeChunk при " << Pair(block_bits, data_bits)
            << " промолчала о двух ошибках в блоке " << part;
      }
    }
  }
}
