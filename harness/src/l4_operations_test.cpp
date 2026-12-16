// Слой L4: операции архиватора целиком, через core_logic::Run. Архивы
// сравниваются с эталонными байтами, распакованные файлы — с исходными.

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "core_logic.h"
#include "parser.h"
#include "support.h"

namespace {

parser::Options Make(const std::string& archive,
                     const std::vector<std::string>& files, int block_bits,
                     int data_bits) {
  parser::Options options;
  options.archive_name_ = archive;
  options.file_names_ = files;
  options.block_bits_ = block_bits;
  options.data_bits_ = data_bits;
  return options;
}

parser::Options Create(const std::string& archive,
                       const std::vector<std::string>& files, int block_bits,
                       int data_bits) {
  parser::Options options = Make(archive, files, block_bits, data_bits);
  options.is_create_ = true;
  return options;
}

parser::Options Extract(const std::string& archive,
                        const std::vector<std::string>& files) {
  parser::Options options = Make(archive, files, 72, 64);
  options.is_extract_ = true;
  return options;
}

class L4Operations : public support::TempTest {};

}  // namespace

TEST_F(L4Operations, CreateMatchesReferenceBytes) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  const ref::Bytes first = support::Pattern(support::Scale(500, 70), 239);
  const ref::Bytes second = support::Pattern(0, 241);
  const ref::Bytes third = support::AllByteValues();
  support::WriteFile("first.bin", first);
  support::WriteFile("second.bin", second);
  support::WriteFile("third.bin", third);
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    ASSERT_TRUE(core_logic::Run(Create(
        "archive.haf", {"first.bin", "second.bin", "third.bin"}, block_bits,
        data_bits)))
        << "core_logic::Run(--create) вернула false при block_bits="
        << block_bits;
    const std::vector<ref::Item> items = {
        {"first.bin", first}, {"second.bin", second}, {"third.bin", third}};
    ASSERT_TRUE(support::BytesEqual(support::ReadFile("archive.haf"),
                                    ref::BuildArchive(block_bits, data_bits, items)))
        << "архив, собранный --create при block_bits=" << block_bits
        << ", не совпал с эталонным байт в байт";
  }
}

TEST_F(L4Operations, ExtractRestoresEveryFile) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  const ref::Bytes first = support::Pattern(support::Scale(400, 80), 251);
  const ref::Bytes second = support::Repeat(0, 65);
  const ref::Bytes third = support::AllByteValues();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    const std::vector<ref::Item> items = {
        {"first.bin", first}, {"second.bin", second}, {"third.bin", third}};
    support::WriteFile("archive.haf",
                       ref::BuildArchive(block_bits, data_bits, items));
    for (std::uint64_t slot = 0; slot < items.size(); ++slot) {
      std::filesystem::remove(items[slot].name);
    }
    ASSERT_TRUE(core_logic::Run(Extract("archive.haf", {})))
        << "core_logic::Run(--extract) вернула false при block_bits="
        << block_bits;
    for (std::uint64_t slot = 0; slot < items.size(); ++slot) {
      ASSERT_TRUE(support::BytesEqual(support::ReadFile(items[slot].name),
                                      items[slot].data))
          << "при block_bits=" << block_bits << " файл " << items[slot].name
          << " распакован неверно";
    }
  }
}

TEST_F(L4Operations, ExtractSurvivesOneErrorInEveryBlock) {
  const ref::Bytes content = support::Pattern(support::Scale(600, 100), 257);
  const ref::Bytes clean = ref::BuildArchive(72, 64, {{"one.bin", content}});
  // Одна ошибка в каждом блоке архива: по 72 бита на блок, в каждом свой сдвиг.
  const std::vector<std::uint64_t> shifts = support::Pick(72, 8, 3);
  for (std::uint64_t slot = 0; slot < shifts.size(); ++slot) {
    ref::Bytes broken = clean;
    for (std::uint64_t bit = shifts[slot]; bit < broken.size() * 8; bit += 72) {
      support::FlipBit(broken, bit);
    }
    support::WriteFile("archive.haf", broken);
    std::filesystem::remove("one.bin");
    ASSERT_TRUE(core_logic::Run(Extract("archive.haf", {})))
        << "core_logic::Run(--extract) не справилась с одной ошибкой в каждом"
           " блоке архива (сдвиг " << shifts[slot] << ")";
    ASSERT_TRUE(support::BytesEqual(support::ReadFile("one.bin"), content))
        << "после одной ошибки в каждом блоке (сдвиг " << shifts[slot]
        << ") файл распакован неверно";
  }
}

TEST_F(L4Operations, ExtractReportsTwoErrorsInOneBlock) {
  const ref::Bytes content = support::Pattern(200, 263);
  ref::Bytes broken = ref::BuildArchive(72, 64, {{"one.bin", content}});
  const std::uint64_t data_start = (8 + 72 + 72) * 8;
  support::FlipBit(broken, data_start + 5);
  support::FlipBit(broken, data_start + 40);
  support::WriteFile("archive.haf", broken);
  EXPECT_FALSE(core_logic::Run(Extract("archive.haf", {})))
      << "core_logic::Run(--extract) промолчала о двух ошибках в одном блоке";
}

TEST_F(L4Operations, ExtractTakesOnlyListedFiles) {
  const ref::Bytes first = support::Pattern(100, 269);
  const ref::Bytes second = support::Pattern(150, 271);
  support::WriteFile("archive.haf",
                     ref::BuildArchive(72, 64, {{"first.bin", first},
                                                {"second.bin", second}}));
  ASSERT_TRUE(core_logic::Run(Extract("archive.haf", {"second.bin"})))
      << "core_logic::Run(--extract) с явным списком вернула false";
  EXPECT_FALSE(std::filesystem::exists("first.bin"))
      << "core_logic::Run(--extract) распаковала файл, которого в списке не"
         " было";
  EXPECT_TRUE(support::BytesEqual(support::ReadFile("second.bin"), second))
      << "core_logic::Run(--extract) распаковала выбранный файл неверно";
}

TEST_F(L4Operations, AppendKeepsArchiveParameters) {
  const ref::Bytes first = support::Pattern(90, 277);
  const ref::Bytes second = support::Pattern(130, 281);
  support::WriteFile("first.bin", first);
  support::WriteFile("second.bin", second);
  ASSERT_TRUE(core_logic::Run(Create("archive.haf", {"first.bin"}, 16, 11)));
  parser::Options append = Make("archive.haf", {"second.bin"}, 72, 64);
  append.is_append_ = true;
  ASSERT_TRUE(core_logic::Run(append))
      << "core_logic::Run(--append) вернула false";
  EXPECT_TRUE(support::BytesEqual(
      support::ReadFile("archive.haf"),
      ref::BuildArchive(16, 11, {{"first.bin", first}, {"second.bin", second}})))
      << "core_logic::Run(--append) дописала запись не теми параметрами:"
         " параметры берутся из самого архива, а не из командной строки";
}

TEST_F(L4Operations, DeleteRemovesOnlyListedFiles) {
  const ref::Bytes first = support::Pattern(90, 283);
  const ref::Bytes second = support::Pattern(130, 293);
  const ref::Bytes third = support::Pattern(7, 307);
  support::WriteFile("first.bin", first);
  support::WriteFile("second.bin", second);
  support::WriteFile("third.bin", third);
  ASSERT_TRUE(core_logic::Run(
      Create("archive.haf", {"first.bin", "second.bin", "third.bin"}, 72, 64)));
  parser::Options remove = Make("archive.haf", {"first.bin", "third.bin"}, 72, 64);
  remove.is_delete_ = true;
  ASSERT_TRUE(core_logic::Run(remove))
      << "core_logic::Run(--delete) вернула false";
  EXPECT_TRUE(support::BytesEqual(support::ReadFile("archive.haf"),
                                  ref::BuildArchive(72, 64, {{"second.bin", second}})))
      << "core_logic::Run(--delete) оставила в архиве не те записи";
}

TEST_F(L4Operations, ConcatenateMergesAndRecodes) {
  const ref::Bytes first = support::Pattern(90, 311);
  const ref::Bytes second = support::Pattern(130, 313);
  const ref::Bytes third = support::Pattern(40, 317);
  support::WriteFile("left.haf", ref::BuildArchive(8, 4, {{"first.bin", first}}));
  support::WriteFile("right.haf",
                     ref::BuildArchive(16, 11, {{"second.bin", second},
                                                {"third.bin", third}}));
  parser::Options concatenate = Make("all.haf", {"left.haf", "right.haf"}, 72, 64);
  concatenate.is_concatenate_ = true;
  ASSERT_TRUE(core_logic::Run(concatenate))
      << "core_logic::Run(--concatenate) вернула false";
  const std::vector<ref::Item> items = {
      {"first.bin", first}, {"second.bin", second}, {"third.bin", third}};
  EXPECT_TRUE(support::BytesEqual(support::ReadFile("all.haf"),
                                  ref::BuildArchive(72, 64, items)))
      << "core_logic::Run(--concatenate) собрала склейку неверно";
  ASSERT_TRUE(core_logic::Run(Extract("all.haf", {})));
  for (std::uint64_t index = 0; index < items.size(); ++index) {
    EXPECT_TRUE(support::BytesEqual(support::ReadFile(items[index].name),
                                    items[index].data))
        << "из склеенного архива файл " << items[index].name
        << " распакован неверно";
  }
}

TEST_F(L4Operations, ListPrintsNamesInOrder) {
  const std::vector<ref::Item> items = {{"first.bin", support::Pattern(90, 331)},
                                        {"second.bin", support::Pattern(0, 337)},
                                        {"third.bin", support::Pattern(200, 347)}};
  support::WriteFile("archive.haf", ref::BuildArchive(72, 64, items));
  parser::Options list = Make("archive.haf", {}, 72, 64);
  list.is_list_ = true;
  ::testing::internal::CaptureStdout();
  const bool ok = core_logic::Run(list);
  const std::string output = ::testing::internal::GetCapturedStdout();
  ASSERT_TRUE(ok) << "core_logic::Run(--list) вернула false";
  EXPECT_EQ(output, "first.bin\nsecond.bin\nthird.bin\n")
      << "core_logic::Run(--list) напечатала не те имена или не в том порядке";
}

TEST_F(L4Operations, MissingArchiveIsAnError) {
  parser::Options list = Make("missing.haf", {}, 72, 64);
  list.is_list_ = true;
  EXPECT_FALSE(core_logic::Run(list))
      << "core_logic::Run(--list) вернула true для несуществующего архива";
  EXPECT_FALSE(core_logic::Run(Extract("missing.haf", {})))
      << "core_logic::Run(--extract) вернула true для несуществующего архива";
  parser::Options append = Make("missing.haf", {}, 72, 64);
  append.is_append_ = true;
  EXPECT_FALSE(core_logic::Run(append))
      << "core_logic::Run(--append) вернула true для несуществующего архива";
  parser::Options remove = Make("missing.haf", {}, 72, 64);
  remove.is_delete_ = true;
  EXPECT_FALSE(core_logic::Run(remove))
      << "core_logic::Run(--delete) вернула true для несуществующего архива";
}
