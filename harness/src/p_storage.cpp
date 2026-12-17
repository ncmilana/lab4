// Слой L0 для lib/storage.cpp: каждая функция файла проверяется по отдельности.
//
// Файл лабы подключается прямо в эту единицу трансляции, поэтому видны и те
// функции, которых нет в storage.h. Программа probe_storage не линкует
// hamarc_lib: hamming.cpp ей собирается отдельной единицей трансляции, а
// storage.cpp подключён сюда.

#include <cstdint>
#include <fstream>
#include <ios>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "support.h"

#include "storage.cpp"  // NOLINT(bugprone-suspicious-include)

namespace {

std::string Name(const std::string& function, const std::string& arguments) {
  return "функция " + function + "(" + arguments + ")";
}

std::string Pair(int block_bits, int data_bits) {
  return "block_bits=" + std::to_string(block_bits) + ", data_bits=" +
         std::to_string(data_bits);
}

class L0Storage : public support::TempTest {
 protected:
  // Кладёт байты в файл и открывает его на чтение.
  void Feed(const ref::Bytes& bytes) {
    support::WriteFile("in.bin", bytes);
    in_.close();
    in_.clear();
    in_.open("in.bin", std::ios::binary);
  }

  std::ofstream Out(const std::string& path) {
    return std::ofstream(path, std::ios::binary);
  }

  std::ifstream in_;
};

}  // namespace

TEST_F(L0Storage, Constants) {
  EXPECT_EQ(storage::kParamsBlockBits, 8)
      << "константа kParamsBlockBits изменилась: секция параметров пишется"
         " кодом (8, 4)";
  EXPECT_EQ(storage::kParamsDataBits, 4)
      << "константа kParamsDataBits изменилась: секция параметров пишется"
         " кодом (8, 4)";
  EXPECT_EQ(storage::kMetaSize, 10)
      << "константа kMetaSize изменилась: заголовок файла — это 2 байта длины"
         " имени плюс 8 байт размера";
  EXPECT_TRUE(ref::ValidPair(storage::kParamsBlockBits, storage::kParamsDataBits))
      << "пара (kParamsBlockBits, kParamsDataBits) не является корректной парой"
         " кода Хэмминга";
}

TEST_F(L0Storage, AppendNumber) {
  const std::vector<std::uint64_t> values = {0, 1, 2, 127, 128, 255, 256, 4096,
                                             65535, 65536, 1234567890123ull};
  for (int byte_count = 0; byte_count <= 8; ++byte_count) {
    for (std::uint64_t index = 0; index < values.size(); ++index) {
      ref::Bytes bytes = {0xEE, 0xEF};
      storage::AppendNumber(bytes, values[index], byte_count);
      ref::Bytes expected = {0xEE, 0xEF};
      ref::Append(expected, ref::Number(values[index], byte_count));
      EXPECT_TRUE(support::BytesEqual(bytes, expected))
          << Name("AppendNumber", "value=" + std::to_string(values[index]) +
                                      ", byte_count=" + std::to_string(byte_count))
          << " дописала число не как big-endian либо затёрла то, что было в"
             " буфере";
    }
  }
}

TEST_F(L0Storage, ReadNumber) {
  const std::vector<std::uint64_t> values = {0, 1, 255, 256, 65535, 65536,
                                             1234567890123ull};
  for (int byte_count = 1; byte_count <= 8; ++byte_count) {
    for (std::uint64_t index = 0; index < values.size(); ++index) {
      ref::Bytes bytes = {0x11, 0x22, 0x33};
      ref::Append(bytes, ref::Number(values[index], byte_count));
      ref::Append(bytes, ref::Bytes({0x44, 0x55}));
      int position = 3;
      const std::uint64_t value = storage::ReadNumber(bytes, position, byte_count);
      const std::uint64_t expected =
          values[index] & (byte_count >= 8 ? ~0ull : ((1ull << (8 * byte_count)) - 1));
      EXPECT_EQ(value, expected)
          << Name("ReadNumber", "byte_count=" + std::to_string(byte_count))
          << " собрала число не как big-endian";
      EXPECT_EQ(position, 3 + byte_count)
          << Name("ReadNumber", "byte_count=" + std::to_string(byte_count))
          << " сдвинула позицию на " << position - 3 << " вместо " << byte_count;
    }
  }
}

TEST_F(L0Storage, EncodedSize) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    for (std::uint64_t size = 0; size <= 300; ++size) {
      EXPECT_EQ(storage::EncodedSize(size, block_bits, data_bits),
                ref::SectionSize(size, block_bits, data_bits))
          << Name("EncodedSize", "size=" + std::to_string(size) + ", " +
                                     Pair(block_bits, data_bits))
          << " посчитала длину закодированных данных неверно: это"
             " ceil(size / data_bits) * block_bits";
    }
  }
}

TEST_F(L0Storage, WriteBytes) {
  const ref::Bytes bytes = {0, 1, 255, 128, 0, 7};
  {
    std::ofstream out = Out("out.bin");
    storage::WriteBytes(out, bytes);
  }
  EXPECT_TRUE(support::BytesEqual(support::ReadFile("out.bin"), bytes))
      << Name("WriteBytes", "6 байт") << " записала в поток не те байты";
  {
    std::ofstream out = Out("empty.bin");
    storage::WriteBytes(out, ref::Bytes());
  }
  EXPECT_EQ(support::ReadFile("empty.bin").size(), 0u)
      << Name("WriteBytes", "пусто") << " что-то записала";
}

TEST_F(L0Storage, ReadBytes) {
  const ref::Bytes source = {10, 20, 30, 40, 50};
  Feed(source);
  ref::Bytes bytes = {77, 77, 77, 77, 77, 77, 77};
  ASSERT_TRUE(storage::ReadBytes(in_, 0, bytes))
      << Name("ReadBytes", "count=0") << " вернула false";
  EXPECT_EQ(bytes.size(), 0u)
      << Name("ReadBytes", "count=0")
      << " не очистила выходной вектор перед чтением";

  ASSERT_TRUE(storage::ReadBytes(in_, 3, bytes))
      << Name("ReadBytes", "count=3") << " вернула false на непустом потоке";
  EXPECT_TRUE(support::BytesEqual(bytes, ref::Bytes({10, 20, 30})))
      << Name("ReadBytes", "count=3") << " прочитала не те байты";

  ASSERT_TRUE(storage::ReadBytes(in_, 2, bytes))
      << Name("ReadBytes", "count=2")
      << " не продолжила чтение с того места, где остановилась";
  EXPECT_TRUE(support::BytesEqual(bytes, ref::Bytes({40, 50})))
      << Name("ReadBytes", "count=2") << " прочитала не те байты";

  EXPECT_FALSE(storage::ReadBytes(in_, 1, bytes))
      << Name("ReadBytes", "count=1")
      << " вернула true, хотя поток кончился";

  Feed(source);
  EXPECT_FALSE(storage::ReadBytes(in_, 6, bytes))
      << Name("ReadBytes", "count=6")
      << " вернула true, хотя в потоке только 5 байт";
}

TEST_F(L0Storage, WriteChunk) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    for (int size = 0; size <= data_bits; ++size) {
      ref::Bytes chunk = support::Pattern(static_cast<std::uint64_t>(size), 3);
      ref::Bytes padded = chunk;
      padded.resize(static_cast<std::uint64_t>(data_bits), 0);
      {
        std::ofstream out = Out("chunk.bin");
        storage::WriteChunk(out, chunk, block_bits, data_bits);
      }
      EXPECT_TRUE(support::BytesEqual(
          support::ReadFile("chunk.bin"),
          ref::EncodeChunk(padded, block_bits, data_bits)))
          << Name("WriteChunk", "size=" + std::to_string(size) + ", " +
                                    Pair(block_bits, data_bits))
          << " записала не то: короткий кусок дополняется нулями до data_bits"
             " байт и кодируется целиком";
    }
  }
}

TEST_F(L0Storage, ReadChunk) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    const std::uint64_t full = static_cast<std::uint64_t>(data_bits);
    const ref::Bytes chunk = support::Pattern(full, 21);
    const ref::Bytes encoded = ref::EncodeChunk(chunk, block_bits, data_bits);

    Feed(encoded);
    std::uint64_t count = full + 5;
    ref::Bytes decoded;
    ASSERT_TRUE(storage::ReadChunk(in_, block_bits, data_bits, count, decoded))
        << Name("ReadChunk", Pair(block_bits, data_bits)) << " вернула false";
    EXPECT_TRUE(support::BytesEqual(decoded, chunk))
        << Name("ReadChunk", Pair(block_bits, data_bits))
        << " раскодировала кусок неверно";
    EXPECT_EQ(count, 5u)
        << Name("ReadChunk", Pair(block_bits, data_bits))
        << " неверно уменьшила остаток: из " << full + 5 << " должно уйти "
        << full;

    Feed(encoded);
    count = full;
    ASSERT_TRUE(storage::ReadChunk(in_, block_bits, data_bits, count, decoded))
        << Name("ReadChunk", Pair(block_bits, data_bits))
        << " вернула false на последнем целом куске";
    EXPECT_TRUE(support::BytesEqual(decoded, chunk))
        << Name("ReadChunk", Pair(block_bits, data_bits))
        << " обрезала последний целый кусок";
    EXPECT_EQ(count, 0u)
        << Name("ReadChunk", Pair(block_bits, data_bits))
        << " не обнулила остаток";

    if (data_bits > 1) {
      Feed(encoded);
      count = full - 1;
      ASSERT_TRUE(storage::ReadChunk(in_, block_bits, data_bits, count, decoded))
          << Name("ReadChunk", Pair(block_bits, data_bits))
          << " вернула false на неполном хвосте";
      ref::Bytes tail = chunk;
      tail.resize(full - 1);
      EXPECT_TRUE(support::BytesEqual(decoded, tail))
          << Name("ReadChunk", Pair(block_bits, data_bits))
          << " не обрезала хвостовой кусок до остатка " << full - 1;
      EXPECT_EQ(count, 0u)
          << Name("ReadChunk", Pair(block_bits, data_bits))
          << " не обнулила остаток после хвостового куска";
    }

    ref::Bytes truncated = encoded;
    truncated.pop_back();
    Feed(truncated);
    count = full;
    EXPECT_FALSE(storage::ReadChunk(in_, block_bits, data_bits, count, decoded))
        << Name("ReadChunk", Pair(block_bits, data_bits))
        << " вернула true на обрезанном куске";

    ref::Bytes broken = encoded;
    support::FlipBit(broken, 0);
    support::FlipBit(broken, 1);
    Feed(broken);
    count = full;
    EXPECT_FALSE(storage::ReadChunk(in_, block_bits, data_bits, count, decoded))
        << Name("ReadChunk", Pair(block_bits, data_bits))
        << " промолчала о двух ошибках в первом блоке куска";
  }
}

TEST_F(L0Storage, WriteSection) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    const std::vector<std::uint64_t> sizes = {
        0, 1, static_cast<std::uint64_t>(data_bits) - 1,
        static_cast<std::uint64_t>(data_bits),
        static_cast<std::uint64_t>(data_bits) + 1,
        static_cast<std::uint64_t>(data_bits) * 2,
        static_cast<std::uint64_t>(data_bits) * 2 + 3};
    for (std::uint64_t slot = 0; slot < sizes.size(); ++slot) {
      const ref::Bytes data = support::Pattern(sizes[slot], 13);
      {
        std::ofstream out = Out("section.bin");
        storage::WriteSection(out, data, block_bits, data_bits);
      }
      EXPECT_TRUE(support::BytesEqual(
          support::ReadFile("section.bin"),
          ref::EncodeSection(data, block_bits, data_bits)))
          << Name("WriteSection", "size=" + std::to_string(sizes[slot]) + ", " +
                                      Pair(block_bits, data_bits))
          << " записала секцию не так, как её читает ReadSection";
    }
  }
}

TEST_F(L0Storage, ReadSection) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    const std::vector<std::uint64_t> sizes = {
        0, 1, static_cast<std::uint64_t>(data_bits),
        static_cast<std::uint64_t>(data_bits) * 2 + 3};
    for (std::uint64_t slot = 0; slot < sizes.size(); ++slot) {
      const ref::Bytes data = support::Pattern(sizes[slot], 29);
      ref::Bytes encoded = ref::EncodeSection(data, block_bits, data_bits);
      // Хвостовой маркер: по нему видно, что ReadSection остановилась там, где
      // кончилась секция, и не съела лишнего.
      ref::Append(encoded, ref::Bytes({0xC3}));
      Feed(encoded);
      ref::Bytes bytes = {9, 9, 9};
      ASSERT_TRUE(storage::ReadSection(in_, sizes[slot], block_bits, data_bits, bytes))
          << Name("ReadSection", "size=" + std::to_string(sizes[slot]) + ", " +
                                     Pair(block_bits, data_bits))
          << " вернула false на целой секции";
      EXPECT_TRUE(support::BytesEqual(bytes, data))
          << Name("ReadSection", "size=" + std::to_string(sizes[slot]) + ", " +
                                     Pair(block_bits, data_bits))
          << " вернула не те данные";
      char marker = 0;
      ASSERT_TRUE(static_cast<bool>(in_.get(marker)))
          << Name("ReadSection", "size=" + std::to_string(sizes[slot]) + ", " +
                                     Pair(block_bits, data_bits))
          << " прочитала из потока больше, чем занимает секция";
      EXPECT_EQ(static_cast<std::uint8_t>(marker), 0xC3)
          << Name("ReadSection", "size=" + std::to_string(sizes[slot]) + ", " +
                                     Pair(block_bits, data_bits))
          << " остановилась не на границе секции";
    }

    const ref::Bytes data = support::Pattern(static_cast<std::uint64_t>(data_bits), 31);
    ref::Bytes encoded = ref::EncodeSection(data, block_bits, data_bits);
    encoded.pop_back();
    Feed(encoded);
    ref::Bytes bytes;
    EXPECT_FALSE(storage::ReadSection(in_, static_cast<std::uint64_t>(data_bits),
                                      block_bits, data_bits, bytes))
        << Name("ReadSection", Pair(block_bits, data_bits))
        << " вернула true на обрезанной секции";
  }
}

TEST_F(L0Storage, StringToBytes) {
  const std::string name = "файл.bin";
  const ref::Bytes bytes = storage::StringToBytes(name);
  EXPECT_TRUE(support::BytesEqual(bytes, ref::FromString(name)))
      << Name("StringToBytes", "\"" + name + "\"")
      << " превратила строку в байты неверно";
  EXPECT_EQ(storage::StringToBytes("").size(), 0u)
      << Name("StringToBytes", "\"\"") << " на пустой строке вернула не пусто";
}

TEST_F(L0Storage, BytesToString) {
  ref::Bytes bytes = ref::FromString("a.txt");
  bytes.push_back(200);
  const std::string text = storage::BytesToString(bytes);
  EXPECT_EQ(text, ref::ToString(bytes))
      << Name("BytesToString", "6 байт") << " собрала строку неверно";
  EXPECT_EQ(storage::BytesToString(ref::Bytes()), std::string())
      << Name("BytesToString", "пусто") << " вернула непустую строку";
}

TEST_F(L0Storage, WriteParams) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    {
      std::ofstream out = Out("params.bin");
      storage::WriteParams(out, block_bits, data_bits);
    }
    EXPECT_TRUE(support::BytesEqual(support::ReadFile("params.bin"),
                                    ref::ParamsSection(block_bits, data_bits)))
        << Name("WriteParams", Pair(block_bits, data_bits))
        << " записала секцию параметров не так, как её читает ReadParams:"
           " это 2 байта block_bits и 2 байта data_bits, закодированные"
           " парой (8, 4)";
  }
}

TEST_F(L0Storage, ReadParams) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    ref::Bytes encoded = ref::ParamsSection(block_bits, data_bits);
    ref::Append(encoded, ref::Bytes({0xC3}));
    Feed(encoded);
    int read_block = 0;
    int read_data = 0;
    ASSERT_TRUE(storage::ReadParams(in_, read_block, read_data))
        << Name("ReadParams", Pair(block_bits, data_bits)) << " вернула false";
    EXPECT_EQ(read_block, block_bits)
        << Name("ReadParams", Pair(block_bits, data_bits))
        << " прочитала block_bits неверно";
    EXPECT_EQ(read_data, data_bits)
        << Name("ReadParams", Pair(block_bits, data_bits))
        << " прочитала data_bits неверно";
    char marker = 0;
    ASSERT_TRUE(static_cast<bool>(in_.get(marker)))
        << Name("ReadParams", Pair(block_bits, data_bits))
        << " съела из потока больше, чем занимает секция параметров";
    EXPECT_EQ(static_cast<std::uint8_t>(marker), 0xC3)
        << Name("ReadParams", Pair(block_bits, data_bits))
        << " остановилась не на границе секции параметров";
  }
}

TEST_F(L0Storage, ReadParamsRejectsBadPair) {
  ref::Bytes params = ref::Number(10, 2);
  ref::Append(params, ref::Number(4, 2));
  Feed(ref::EncodeSection(params, 8, 4));
  int block_bits = 0;
  int data_bits = 0;
  EXPECT_FALSE(storage::ReadParams(in_, block_bits, data_bits))
      << Name("ReadParams", "block_bits=10, data_bits=4")
      << " приняла несогласованную пару параметров: она обязана проверять её"
         " через hamming::IsValidBlock";
  Feed(ref::Bytes({1, 2, 3}));
  EXPECT_FALSE(storage::ReadParams(in_, block_bits, data_bits))
      << Name("ReadParams", "обрезанный файл") << " вернула true";
}

TEST_F(L0Storage, ReadParamsSurvivesOneBitError) {
  for (std::uint64_t bit = 0; bit < 64; ++bit) {
    ref::Bytes encoded = ref::ParamsSection(72, 64);
    support::FlipBit(encoded, bit);
    Feed(encoded);
    int block_bits = 0;
    int data_bits = 0;
    ASSERT_TRUE(storage::ReadParams(in_, block_bits, data_bits))
        << Name("ReadParams", "одна ошибка в бите " + std::to_string(bit))
        << " не смогла восстановить параметры";
    EXPECT_EQ(block_bits, 72)
        << Name("ReadParams", "одна ошибка в бите " + std::to_string(bit))
        << " восстановила block_bits неверно";
    EXPECT_EQ(data_bits, 64)
        << Name("ReadParams", "одна ошибка в бите " + std::to_string(bit))
        << " восстановила data_bits неверно";
  }
}

TEST_F(L0Storage, WriteFileHeader) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  const std::vector<std::string> names = {"", "a", "a.txt", "очень-длинное-имя-файла.bin"};
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    for (std::uint64_t slot = 0; slot < names.size(); ++slot) {
      const std::uint64_t size = 1234;
      {
        std::ofstream out = Out("header.bin");
        storage::WriteFileHeader(out, names[slot], size, block_bits, data_bits);
      }
      ref::Bytes expected =
          ref::EncodeSection(ref::RawHeader(names[slot], size), block_bits, data_bits);
      ref::Append(expected, ref::EncodeSection(ref::FromString(names[slot]),
                                               block_bits, data_bits));
      EXPECT_TRUE(support::BytesEqual(support::ReadFile("header.bin"), expected))
          << Name("WriteFileHeader", "name=\"" + names[slot] + "\", " +
                                         Pair(block_bits, data_bits))
          << " записала заголовок не так, как его читает ReadFileHeader: это"
             " секция из 2 байт длины имени и 8 байт размера, а следом секция"
             " с байтами имени";
    }
  }
}

TEST_F(L0Storage, ReadFileHeader) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  const std::vector<std::string> names = {"", "a", "a.txt",
                                          "очень-длинное-имя-файла.bin"};
  const std::vector<std::uint64_t> sizes = {0, 1, 255, 65536, 1234567890ull};
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    for (std::uint64_t slot = 0; slot < names.size(); ++slot) {
      for (std::uint64_t size_slot = 0; size_slot < sizes.size(); ++size_slot) {
        ref::Bytes encoded = ref::EncodeSection(
            ref::RawHeader(names[slot], sizes[size_slot]), block_bits, data_bits);
        ref::Append(encoded, ref::EncodeSection(ref::FromString(names[slot]),
                                                block_bits, data_bits));
        ref::Append(encoded, ref::Bytes({0xC3}));
        Feed(encoded);
        std::string name = "мусор";
        std::uint64_t file_size = 777;
        ASSERT_TRUE(storage::ReadFileHeader(in_, block_bits, data_bits, name,
                                            file_size))
            << Name("ReadFileHeader", Pair(block_bits, data_bits))
            << " вернула false на целом заголовке";
        EXPECT_EQ(name, names[slot])
            << Name("ReadFileHeader", Pair(block_bits, data_bits))
            << " прочитала имя файла неверно";
        EXPECT_EQ(file_size, sizes[size_slot])
            << Name("ReadFileHeader", Pair(block_bits, data_bits))
            << " прочитала размер файла неверно";
        char marker = 0;
        ASSERT_TRUE(static_cast<bool>(in_.get(marker)))
            << Name("ReadFileHeader", Pair(block_bits, data_bits))
            << " съела из потока больше, чем занимает заголовок";
        EXPECT_EQ(static_cast<std::uint8_t>(marker), 0xC3)
            << Name("ReadFileHeader", Pair(block_bits, data_bits))
            << " остановилась не на границе заголовка: следом должны идти"
               " данные файла";
      }
    }
    Feed(ref::Bytes({1, 2, 3}));
    std::string name;
    std::uint64_t file_size = 0;
    EXPECT_FALSE(storage::ReadFileHeader(in_, block_bits, data_bits, name, file_size))
        << Name("ReadFileHeader", Pair(block_bits, data_bits))
        << " вернула true на обрезанном заголовке";
  }
}

TEST_F(L0Storage, WriteFileData) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    const std::vector<std::uint64_t> sizes = {
        0, 1, static_cast<std::uint64_t>(data_bits),
        static_cast<std::uint64_t>(data_bits) * 3 + 1};
    for (std::uint64_t slot = 0; slot < sizes.size(); ++slot) {
      const ref::Bytes content = support::Pattern(sizes[slot], 41);
      support::WriteFile("source.bin", content);
      {
        std::ifstream source("source.bin", std::ios::binary);
        std::ofstream out = Out("data.bin");
        storage::WriteFileData(out, source, block_bits, data_bits);
      }
      EXPECT_TRUE(support::BytesEqual(
          support::ReadFile("data.bin"),
          ref::EncodeSection(content, block_bits, data_bits)))
          << Name("WriteFileData", "size=" + std::to_string(sizes[slot]) + ", " +
                                       Pair(block_bits, data_bits))
          << " записала данные файла не так, как их читает ReadFileData";
    }
  }
}

TEST_F(L0Storage, ReadFileData) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    const std::vector<std::uint64_t> sizes = {
        0, 1, static_cast<std::uint64_t>(data_bits),
        static_cast<std::uint64_t>(data_bits) * 3 + 1};
    for (std::uint64_t slot = 0; slot < sizes.size(); ++slot) {
      const ref::Bytes content = support::Pattern(sizes[slot], 43);
      ref::Bytes encoded = ref::EncodeSection(content, block_bits, data_bits);
      ref::Append(encoded, ref::Bytes({0xC3}));
      Feed(encoded);
      {
        std::ofstream target = Out("target.bin");
        ASSERT_TRUE(storage::ReadFileData(in_, target, sizes[slot], block_bits,
                                          data_bits))
            << Name("ReadFileData", "size=" + std::to_string(sizes[slot]) + ", " +
                                        Pair(block_bits, data_bits))
            << " вернула false на целых данных";
      }
      EXPECT_TRUE(support::BytesEqual(support::ReadFile("target.bin"), content))
          << Name("ReadFileData", "size=" + std::to_string(sizes[slot]) + ", " +
                                      Pair(block_bits, data_bits))
          << " восстановила содержимое файла неверно";
      char marker = 0;
      ASSERT_TRUE(static_cast<bool>(in_.get(marker)))
          << Name("ReadFileData", "size=" + std::to_string(sizes[slot]) + ", " +
                                      Pair(block_bits, data_bits))
          << " прочитала из потока больше, чем занимают данные";
      EXPECT_EQ(static_cast<std::uint8_t>(marker), 0xC3)
          << Name("ReadFileData", "size=" + std::to_string(sizes[slot]) + ", " +
                                      Pair(block_bits, data_bits))
          << " остановилась не на границе данных файла";
    }

    const ref::Bytes content = support::Pattern(static_cast<std::uint64_t>(data_bits), 47);
    ref::Bytes encoded = ref::EncodeSection(content, block_bits, data_bits);
    encoded.pop_back();
    Feed(encoded);
    std::ofstream target = Out("short.bin");
    EXPECT_FALSE(storage::ReadFileData(in_, target, content.size(), block_bits,
                                       data_bits))
        << Name("ReadFileData", Pair(block_bits, data_bits))
        << " вернула true на обрезанных данных";
  }
}

TEST_F(L0Storage, SkipFileData) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    const std::vector<std::uint64_t> sizes = {
        0, 1, static_cast<std::uint64_t>(data_bits),
        static_cast<std::uint64_t>(data_bits) * 3 + 1};
    for (std::uint64_t slot = 0; slot < sizes.size(); ++slot) {
      const ref::Bytes content = support::Pattern(sizes[slot], 53);
      ref::Bytes encoded = ref::EncodeSection(content, block_bits, data_bits);
      ref::Append(encoded, ref::Bytes({0xC3}));
      Feed(encoded);
      storage::SkipFileData(in_, sizes[slot], block_bits, data_bits);
      char marker = 0;
      ASSERT_TRUE(static_cast<bool>(in_.get(marker)))
          << Name("SkipFileData", "size=" + std::to_string(sizes[slot]) + ", " +
                                      Pair(block_bits, data_bits))
          << " перепрыгнула дальше конца данных файла";
      EXPECT_EQ(static_cast<std::uint8_t>(marker), 0xC3)
          << Name("SkipFileData", "size=" + std::to_string(sizes[slot]) + ", " +
                                      Pair(block_bits, data_bits))
          << " сдвинула поток не на EncodedSize байт";
    }
  }
}

TEST_F(L0Storage, CopyFileData) {
  const std::vector<std::pair<int, int>> pairs = support::SmallPairs();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int in_block = pairs[index].first;
    const int in_data = pairs[index].second;
    const int out_block = 72;
    const int out_data = 64;
    const std::vector<std::uint64_t> sizes = {
        0, 1, static_cast<std::uint64_t>(in_data) * 3 + 1, 100};
    for (std::uint64_t slot = 0; slot < sizes.size(); ++slot) {
      const ref::Bytes content = support::Pattern(sizes[slot], 59);
      ref::Bytes encoded = ref::EncodeSection(content, in_block, in_data);
      ref::Append(encoded, ref::Bytes({0xC3}));
      Feed(encoded);
      {
        std::ofstream out = Out("copy.bin");
        ASSERT_TRUE(storage::CopyFileData(in_, out, sizes[slot], in_block, in_data,
                                          out_block, out_data))
            << Name("CopyFileData", "size=" + std::to_string(sizes[slot]) +
                                        ", вход " + Pair(in_block, in_data))
            << " вернула false";
      }
      EXPECT_TRUE(support::BytesEqual(
          support::ReadFile("copy.bin"),
          ref::EncodeSection(content, out_block, out_data)))
          << Name("CopyFileData", "size=" + std::to_string(sizes[slot]) +
                                      ", вход " + Pair(in_block, in_data) +
                                      ", выход " + Pair(out_block, out_data))
          << " перекодировала данные неверно: на выходе должна получиться та же"
             " секция, но с другими параметрами";
      char marker = 0;
      ASSERT_TRUE(static_cast<bool>(in_.get(marker)))
          << Name("CopyFileData", "size=" + std::to_string(sizes[slot]))
          << " прочитала из входного потока больше, чем занимают данные";
      EXPECT_EQ(static_cast<std::uint8_t>(marker), 0xC3)
          << Name("CopyFileData", "size=" + std::to_string(sizes[slot]))
          << " остановилась не на границе данных файла";
    }
  }
}

// Ниже — ветки отказа функций чтения. Они нужны потому, что без них правка
// `return false` на `return true` внутри такой ветки проходит незамеченной:
// данные читаются неправильно, а функция отчитывается об успехе.

TEST_F(L0Storage, ReadSectionRefusesDoubleError) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    const ref::Bytes content =
        support::Pattern(static_cast<std::uint64_t>(data_bits) * 2 + 1, 191);
    ref::Bytes encoded = ref::EncodeSection(content, block_bits, data_bits);
    // Два бита в одном блоке: такую секцию восстановить нельзя, и ReadSection
    // обязана это заметить, а не вернуть повреждённые байты с ответом true.
    support::FlipBit(encoded, 0);
    support::FlipBit(encoded, 1);
    Feed(encoded);
    ref::Bytes bytes;
    EXPECT_FALSE(storage::ReadSection(in_, content.size(), block_bits, data_bits,
                                      bytes))
        << Name("ReadSection", Pair(block_bits, data_bits))
        << " вернула true на секции, в первом блоке которой две ошибки:"
           " DecodeChunk о них сообщила, а ReadSection этот ответ потеряла";
  }
}

TEST_F(L0Storage, ReadFileHeaderRefusesCutName) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    // Заголовок цел, а секция с именем файла обрезана до одного байта.
    ref::Bytes encoded = ref::EncodeSection(ref::RawHeader("name.bin", 10),
                                            block_bits, data_bits);
    ref::Append(encoded, ref::Bytes({0x11}));
    Feed(encoded);
    std::string name = "мусор";
    std::uint64_t file_size = 777;
    EXPECT_FALSE(storage::ReadFileHeader(in_, block_bits, data_bits, name,
                                         file_size))
        << Name("ReadFileHeader", Pair(block_bits, data_bits))
        << " вернула true, хотя секция с именем файла обрезана: имя прочитать"
           " было неоткуда";

    // То же, но имя не обрезано, а испорчено двумя ошибками в одном блоке.
    ref::Bytes broken = ref::EncodeSection(ref::RawHeader("name.bin", 10),
                                           block_bits, data_bits);
    const std::uint64_t name_start = broken.size() * 8;
    ref::Append(broken, ref::EncodeSection(ref::FromString("name.bin"),
                                           block_bits, data_bits));
    support::FlipBit(broken, name_start);
    support::FlipBit(broken, name_start + 1);
    Feed(broken);
    EXPECT_FALSE(storage::ReadFileHeader(in_, block_bits, data_bits, name,
                                         file_size))
        << Name("ReadFileHeader", Pair(block_bits, data_bits))
        << " вернула true, хотя в блоке с именем файла две ошибки";
  }
}

TEST_F(L0Storage, CopyFileDataRefusesBrokenSource) {
  const int in_block = 8;
  const int in_data = 4;
  const ref::Bytes content = support::Pattern(100, 193);

  ref::Bytes encoded = ref::EncodeSection(content, in_block, in_data);
  support::FlipBit(encoded, 0);
  support::FlipBit(encoded, 1);
  Feed(encoded);
  {
    std::ofstream out = Out("copy.bin");
    EXPECT_FALSE(storage::CopyFileData(in_, out, content.size(), in_block, in_data,
                                       72, 64))
        << Name("CopyFileData", "в первом блоке источника две ошибки")
        << " вернула true: неисправимую ошибку при переносе данных нужно"
           " передать наверх, иначе в новый архив уедет мусор";
  }

  ref::Bytes cut = ref::EncodeSection(content, in_block, in_data);
  cut.resize(cut.size() / 2);
  Feed(cut);
  {
    std::ofstream out = Out("copy2.bin");
    EXPECT_FALSE(storage::CopyFileData(in_, out, content.size(), in_block, in_data,
                                       72, 64))
        << Name("CopyFileData", "источник обрезан на половине данных")
        << " вернула true";
  }
}
