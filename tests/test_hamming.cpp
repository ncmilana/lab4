#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

#include "hamming.h"

TEST(Hamming, ValidBlocks) {
  EXPECT_TRUE(hamming::IsValidBlock(8, 4));
  EXPECT_TRUE(hamming::IsValidBlock(16, 11));
  EXPECT_TRUE(hamming::IsValidBlock(72, 64));
  EXPECT_FALSE(hamming::IsValidBlock(10, 4));
  EXPECT_FALSE(hamming::IsValidBlock(8, 0));
}

TEST(Hamming, EncodeExample) {
  std::vector<uint8_t> data = {1, 0, 1, 1};
  std::vector<uint8_t> expected = {0, 0, 1, 1, 0, 0, 1, 1};
  EXPECT_EQ(hamming::EncodeBlock(data, 8), expected);
}

TEST(Hamming, FixOneError) {
  std::vector<uint8_t> data = {1, 0, 1, 1};
  std::vector<uint8_t> block = hamming::EncodeBlock(data, 8);
  block[6] ^= 1;
  EXPECT_TRUE(hamming::FixBlock(block));
  EXPECT_EQ(hamming::ExtractBits(block), data);
}

TEST(Hamming, DetectTwoErrors) {
  std::vector<uint8_t> data = {1, 0, 1, 1};
  std::vector<uint8_t> block = hamming::EncodeBlock(data, 8);
  block[3] ^= 1;
  block[5] ^= 1;
  EXPECT_FALSE(hamming::FixBlock(block));
}