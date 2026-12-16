// Слой L2: формат архива на диске через заголовок storage.h. Проверяются
// байты секций, границы между секциями и поведение на порче.

#include <cstdint>
#include <fstream>
#include <ios>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "storage.h"
#include "support.h"

namespace {

std::string Pair(int block_bits, int data_bits) {
  return "block_bits=" + std::to_string(block_bits) + ", data_bits=" +
         std::to_string(data_bits);
}

class L2Storage : public support::TempTest {
 protected:
  // Пишет в файл полную запись архива: параметры, заголовок, имя, данные.
  void BuildEntry(const std::string& path, int block_bits, int data_bits,
                  const std::string& name, const ref::Bytes& content) {
    support::WriteFile("content.bin", content);
    std::ofstream out(path, std::ios::binary);
    std::ifstream source("content.bin", std::ios::binary);
    storage::WriteParams(out, block_bits, data_bits);
    storage::WriteFileHeader(out, name, content.size(), block_bits, data_bits);
    storage::WriteFileData(out, source, block_bits, data_bits);
  }
};

}  // namespace

TEST_F(L2Storage, ParamsRoundTrip) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    {
      std::ofstream out("params.bin", std::ios::binary);
      storage::WriteParams(out, block_bits, data_bits);
    }
    EXPECT_TRUE(support::BytesEqual(support::ReadFile("params.bin"),
                                    ref::ParamsSection(block_bits, data_bits)))
        << "storage::WriteParams при " << Pair(block_bits, data_bits)
        << " записала секцию параметров не байт в байт как эталон";
    std::ifstream in("params.bin", std::ios::binary);
    int read_block = 0;
    int read_data = 0;
    ASSERT_TRUE(storage::ReadParams(in, read_block, read_data))
        << "storage::ReadParams не прочитала то, что записала"
           " storage::WriteParams при " << Pair(block_bits, data_bits);
    EXPECT_EQ(read_block, block_bits)
        << "storage::ReadParams вернула не тот block_bits";
    EXPECT_EQ(read_data, data_bits)
        << "storage::ReadParams вернула не тот data_bits";
  }
}

TEST_F(L2Storage, EntryRoundTrip) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  const std::vector<std::string> names = {"a", "file.bin", "имя-с-кириллицей.txt"};
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    for (std::uint64_t slot = 0; slot < names.size(); ++slot) {
      const ref::Bytes content =
          support::Pattern(support::Scale(200, 40), 191 + static_cast<std::uint32_t>(slot));
      BuildEntry("entry.bin", block_bits, data_bits, names[slot], content);

      ref::Bytes expected = ref::ParamsSection(block_bits, data_bits);
      ref::Append(expected, ref::EncodeSection(ref::RawHeader(names[slot],
                                                              content.size()),
                                               block_bits, data_bits));
      ref::Append(expected,
                  ref::EncodeSection(ref::FromString(names[slot]), block_bits,
                                     data_bits));
      ref::Append(expected, ref::EncodeSection(content, block_bits, data_bits));
      ASSERT_TRUE(support::BytesEqual(support::ReadFile("entry.bin"), expected))
          << "запись архива при " << Pair(block_bits, data_bits)
          << " собрана не так, как её собирает эталон: смотри WriteParams,"
             " WriteFileHeader, WriteFileData";

      std::ifstream in("entry.bin", std::ios::binary);
      int read_block = 0;
      int read_data = 0;
      ASSERT_TRUE(storage::ReadParams(in, read_block, read_data));
      std::string name;
      std::uint64_t file_size = 0;
      ASSERT_TRUE(storage::ReadFileHeader(in, read_block, read_data, name, file_size))
          << "storage::ReadFileHeader не прочитала заголовок при "
          << Pair(block_bits, data_bits);
      EXPECT_EQ(name, names[slot])
          << "storage::ReadFileHeader вернула не то имя при "
          << Pair(block_bits, data_bits);
      EXPECT_EQ(file_size, content.size())
          << "storage::ReadFileHeader вернула не тот размер при "
          << Pair(block_bits, data_bits);
      {
        std::ofstream target("back.bin", std::ios::binary);
        ASSERT_TRUE(storage::ReadFileData(in, target, file_size, read_block,
                                          read_data))
            << "storage::ReadFileData не прочитала данные при "
            << Pair(block_bits, data_bits);
      }
      EXPECT_TRUE(support::BytesEqual(support::ReadFile("back.bin"), content))
          << "storage::ReadFileData восстановила содержимое неверно при "
          << Pair(block_bits, data_bits);
    }
  }
}

TEST_F(L2Storage, SkipLandsWhereReadLands) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    const ref::Bytes first = support::Pattern(support::Scale(150, 30), 211);
    const ref::Bytes second = support::Pattern(support::Scale(70, 20), 223);
    support::WriteFile(
        "archive.haf",
        ref::BuildArchive(block_bits, data_bits,
                          {{"first.bin", first}, {"second.bin", second}}));
    std::ifstream in("archive.haf", std::ios::binary);
    int read_block = 0;
    int read_data = 0;
    ASSERT_TRUE(storage::ReadParams(in, read_block, read_data));
    std::string name;
    std::uint64_t file_size = 0;
    ASSERT_TRUE(storage::ReadFileHeader(in, read_block, read_data, name, file_size));
    storage::SkipFileData(in, file_size, read_block, read_data);
    ASSERT_TRUE(storage::ReadFileHeader(in, read_block, read_data, name, file_size))
        << "после storage::SkipFileData при " << Pair(block_bits, data_bits)
        << " поток встал не на начало следующей записи";
    EXPECT_EQ(name, "second.bin")
        << "после storage::SkipFileData при " << Pair(block_bits, data_bits)
        << " прочиталось не то имя: длина пропускаемых данных считается"
           " функцией EncodedSize";
    EXPECT_EQ(file_size, second.size())
        << "после storage::SkipFileData при " << Pair(block_bits, data_bits)
        << " прочитался не тот размер";
  }
}

TEST_F(L2Storage, CopyFileDataChangesParameters) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  const ref::Bytes content = support::Pattern(support::Scale(300, 60), 227);
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int out_block = pairs[index].first;
    const int out_data = pairs[index].second;
    support::WriteFile("in.bin", ref::EncodeSection(content, 72, 64));
    {
      std::ifstream in("in.bin", std::ios::binary);
      std::ofstream out("out.bin", std::ios::binary);
      ASSERT_TRUE(storage::CopyFileData(in, out, content.size(), 72, 64, out_block,
                                        out_data))
          << "storage::CopyFileData вернула false при выходной паре "
          << Pair(out_block, out_data);
    }
    EXPECT_TRUE(support::BytesEqual(support::ReadFile("out.bin"),
                                    ref::EncodeSection(content, out_block, out_data)))
        << "storage::CopyFileData перекодировала данные неверно при выходной"
           " паре " << Pair(out_block, out_data);
  }
}

TEST_F(L2Storage, OneBitErrorAnywhereIsRepaired) {
  const ref::Bytes content = support::Pattern(support::Scale(300, 70), 229);
  const ref::Bytes clean =
      ref::BuildArchive(72, 64, {{"one.bin", content}});
  const std::vector<std::uint64_t> flips =
      support::Pick(clean.size() * 8, 60, 8);
  for (std::uint64_t slot = 0; slot < flips.size(); ++slot) {
    ref::Bytes broken = clean;
    support::FlipBit(broken, flips[slot]);
    support::WriteFile("archive.haf", broken);
    std::ifstream in("archive.haf", std::ios::binary);
    int block_bits = 0;
    int data_bits = 0;
    ASSERT_TRUE(storage::ReadParams(in, block_bits, data_bits))
        << "storage::ReadParams не пережила одиночную ошибку в бите "
        << flips[slot];
    std::string name;
    std::uint64_t file_size = 0;
    ASSERT_TRUE(storage::ReadFileHeader(in, block_bits, data_bits, name, file_size))
        << "storage::ReadFileHeader не пережила одиночную ошибку в бите "
        << flips[slot];
    {
      std::ofstream target("back.bin", std::ios::binary);
      ASSERT_TRUE(storage::ReadFileData(in, target, file_size, block_bits, data_bits))
          << "storage::ReadFileData не пережила одиночную ошибку в бите "
          << flips[slot];
    }
    EXPECT_EQ(name, "one.bin")
        << "после одиночной ошибки в бите " << flips[slot]
        << " имя файла восстановлено неверно";
    EXPECT_TRUE(support::BytesEqual(support::ReadFile("back.bin"), content))
        << "после одиночной ошибки в бите " << flips[slot]
        << " содержимое файла восстановлено неверно";
  }
}

TEST_F(L2Storage, TwoErrorsInOneBlockAreReported) {
  const ref::Bytes content = support::Pattern(64, 233);
  const ref::Bytes clean = ref::BuildArchive(72, 64, {{"one.bin", content}});
  // Два бита одного блока: блок данных начинается после параметров (8 байт),
  // заголовка (72 байта) и имени (72 байта).
  const std::uint64_t data_start = (8 + 72 + 72) * 8;
  ref::Bytes broken = clean;
  support::FlipBit(broken, data_start + 3);
  support::FlipBit(broken, data_start + 17);
  support::WriteFile("archive.haf", broken);
  std::ifstream in("archive.haf", std::ios::binary);
  int block_bits = 0;
  int data_bits = 0;
  ASSERT_TRUE(storage::ReadParams(in, block_bits, data_bits));
  std::string name;
  std::uint64_t file_size = 0;
  ASSERT_TRUE(storage::ReadFileHeader(in, block_bits, data_bits, name, file_size));
  std::ofstream target("back.bin", std::ios::binary);
  EXPECT_FALSE(storage::ReadFileData(in, target, file_size, block_bits, data_bits))
      << "storage::ReadFileData промолчала о двух ошибках в одном блоке данных:"
         " такую порчу код Хэмминга исправить не может и обязан о ней сообщить";
}
