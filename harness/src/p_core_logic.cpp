// Слой L0 для lib/core_logic.cpp: каждая функция файла проверяется по
// отдельности. Из core_logic.h наружу смотрит только Run, поэтому файл лабы
// подключается прямо в эту единицу трансляции; storage.cpp и hamming.cpp
// собираются отдельными единицами трансляции.

#include <cstdint>
#include <fstream>
#include <ios>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "support.h"

#include "core_logic.cpp"  // NOLINT(bugprone-suspicious-include)

namespace {

std::string Name(const std::string& function, const std::string& arguments) {
  return "функция " + function + "(" + arguments + ")";
}

parser::Options MakeOptions(const std::string& archive,
                            const std::vector<std::string>& files,
                            int block_bits, int data_bits) {
  parser::Options options;
  options.archive_name_ = archive;
  options.file_names_ = files;
  options.block_bits_ = block_bits;
  options.data_bits_ = data_bits;
  return options;
}

class L0Core : public support::TempTest {
 protected:
  void PutSource(const std::string& name, const ref::Bytes& content) {
    support::WriteFile(name, content);
  }

  ref::Bytes Archive(const std::string& name) { return support::ReadFile(name); }
};

}  // namespace

TEST_F(L0Core, IsInList) {
  const std::vector<std::string> names = {"a.txt", "b.txt", "a.txt"};
  EXPECT_TRUE(core_logic::IsInList(names, "a.txt"))
      << Name("IsInList", "\"a.txt\"") << " не нашла имя, которое в списке есть";
  EXPECT_TRUE(core_logic::IsInList(names, "b.txt"))
      << Name("IsInList", "\"b.txt\"") << " не нашла последнее имя списка";
  EXPECT_FALSE(core_logic::IsInList(names, "c.txt"))
      << Name("IsInList", "\"c.txt\"") << " нашла имя, которого в списке нет";
  EXPECT_FALSE(core_logic::IsInList(names, "a"))
      << Name("IsInList", "\"a\"")
      << " сравнивает имена не целиком: префикс совпадать не должен";
  EXPECT_FALSE(core_logic::IsInList({}, "a.txt"))
      << Name("IsInList", "пустой список") << " что-то нашла";
}

TEST_F(L0Core, ShouldExtract) {
  EXPECT_TRUE(core_logic::ShouldExtract("a.txt", {}))
      << Name("ShouldExtract", "\"a.txt\", пустой список")
      << " должна возвращать true: без явного списка распаковывается всё";
  EXPECT_TRUE(core_logic::ShouldExtract("a.txt", {"b.txt", "a.txt"}))
      << Name("ShouldExtract", "\"a.txt\", список из двух имён")
      << " не нашла имя в списке";
  EXPECT_FALSE(core_logic::ShouldExtract("c.txt", {"b.txt", "a.txt"}))
      << Name("ShouldExtract", "\"c.txt\", список из двух имён")
      << " разрешила распаковать файл, которого в списке нет";
}

TEST_F(L0Core, AddFile) {
  const std::vector<std::pair<int, int>> pairs = support::SmallPairs();
  const ref::Bytes content = support::Pattern(100, 61);
  PutSource("one.bin", content);
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    {
      std::ofstream out("piece.bin", std::ios::binary);
      ASSERT_TRUE(core_logic::AddFile(out, "one.bin", block_bits, data_bits))
          << Name("AddFile", "\"one.bin\"") << " вернула false";
    }
    ref::Bytes expected =
        ref::EncodeSection(ref::RawHeader("one.bin", content.size()), block_bits,
                           data_bits);
    ref::Append(expected,
                ref::EncodeSection(ref::FromString("one.bin"), block_bits, data_bits));
    ref::Append(expected, ref::EncodeSection(content, block_bits, data_bits));
    EXPECT_TRUE(support::BytesEqual(Archive("piece.bin"), expected))
        << Name("AddFile", "\"one.bin\", block_bits=" + std::to_string(block_bits))
        << " записала запись архива не так, как её читает ReadFileHeader плюс"
           " ReadFileData";
  }
  std::ofstream out("nothing.bin", std::ios::binary);
  EXPECT_FALSE(core_logic::AddFile(out, "missing.bin", 72, 64))
      << Name("AddFile", "\"missing.bin\"")
      << " вернула true для файла, которого нет";
}

TEST_F(L0Core, AddFileStoresOnlyFileName) {
  std::filesystem::create_directories("sub");
  const ref::Bytes content = support::Pattern(10, 63);
  PutSource("sub/inner.bin", content);
  {
    std::ofstream out("piece.bin", std::ios::binary);
    ASSERT_TRUE(core_logic::AddFile(out, "sub/inner.bin", 72, 64))
        << Name("AddFile", "\"sub/inner.bin\"") << " вернула false";
  }
  ref::Bytes expected =
      ref::EncodeSection(ref::RawHeader("inner.bin", content.size()), 72, 64);
  ref::Append(expected, ref::EncodeSection(ref::FromString("inner.bin"), 72, 64));
  ref::Append(expected, ref::EncodeSection(content, 72, 64));
  EXPECT_TRUE(support::BytesEqual(Archive("piece.bin"), expected))
      << Name("AddFile", "\"sub/inner.bin\"")
      << " должна класть в архив только имя файла, без пути";
}

TEST_F(L0Core, Create) {
  const std::vector<std::pair<int, int>> pairs = support::SmallPairs();
  const ref::Bytes first = support::Pattern(70, 67);
  const ref::Bytes second = support::Pattern(3, 71);
  PutSource("first.bin", first);
  PutSource("second.bin", second);
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    const parser::Options options =
        MakeOptions("archive.haf", {"first.bin", "second.bin"}, block_bits, data_bits);
    ASSERT_TRUE(core_logic::Create(options))
        << Name("Create", "два файла, block_bits=" + std::to_string(block_bits))
        << " вернула false";
    const std::vector<ref::Item> items = {{"first.bin", first},
                                          {"second.bin", second}};
    EXPECT_TRUE(support::BytesEqual(Archive("archive.haf"),
                                    ref::BuildArchive(block_bits, data_bits, items)))
        << Name("Create", "два файла, block_bits=" + std::to_string(block_bits))
        << " собрала архив не байт в байт так, как его читают ReadParams,"
           " ReadFileHeader и ReadFileData";
  }
  EXPECT_FALSE(core_logic::Create(MakeOptions("bad.haf", {"missing.bin"}, 72, 64)))
      << Name("Create", "несуществующий файл") << " вернула true";
}

TEST_F(L0Core, CreateEmptyArchive) {
  ASSERT_TRUE(core_logic::Create(MakeOptions("empty.haf", {}, 72, 64)))
      << Name("Create", "без файлов") << " вернула false";
  EXPECT_TRUE(support::BytesEqual(Archive("empty.haf"),
                                  ref::BuildArchive(72, 64, {})))
      << Name("Create", "без файлов")
      << " записала не только секцию параметров";
}

TEST_F(L0Core, ExtractFile) {
  const ref::Bytes content = support::Pattern(80, 73);
  support::WriteFile("data.bin", ref::EncodeSection(content, 72, 64));
  std::ifstream in("data.bin", std::ios::binary);
  ASSERT_TRUE(core_logic::ExtractFile(in, "out.bin", content.size(), 72, 64))
      << Name("ExtractFile", "\"out.bin\"") << " вернула false";
  EXPECT_TRUE(support::BytesEqual(support::ReadFile("out.bin"), content))
      << Name("ExtractFile", "\"out.bin\"")
      << " записала в файл не то содержимое";
}

TEST_F(L0Core, Extract) {
  const std::vector<std::pair<int, int>> pairs = support::SmallPairs();
  const ref::Bytes first = support::Pattern(90, 79);
  const ref::Bytes second = support::Pattern(1, 83);
  const std::vector<ref::Item> items = {{"first.bin", first}, {"second.bin", second}};
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const int block_bits = pairs[index].first;
    const int data_bits = pairs[index].second;
    support::WriteFile("archive.haf",
                       ref::BuildArchive(block_bits, data_bits, items));
    std::filesystem::remove("first.bin");
    std::filesystem::remove("second.bin");
    ASSERT_TRUE(core_logic::Extract(MakeOptions("archive.haf", {}, 72, 64)))
        << Name("Extract", "block_bits=" + std::to_string(block_bits))
        << " вернула false";
    EXPECT_TRUE(support::BytesEqual(support::ReadFile("first.bin"), first))
        << Name("Extract", "block_bits=" + std::to_string(block_bits))
        << " распаковала первый файл неверно";
    EXPECT_TRUE(support::BytesEqual(support::ReadFile("second.bin"), second))
        << Name("Extract", "block_bits=" + std::to_string(block_bits))
        << " распаковала второй файл неверно";
  }
}

TEST_F(L0Core, ExtractSelected) {
  const ref::Bytes first = support::Pattern(90, 89);
  const ref::Bytes second = support::Pattern(140, 97);
  const std::vector<ref::Item> items = {{"first.bin", first}, {"second.bin", second}};
  support::WriteFile("archive.haf", ref::BuildArchive(72, 64, items));
  ASSERT_TRUE(core_logic::Extract(MakeOptions("archive.haf", {"second.bin"}, 72, 64)))
      << Name("Extract", "список из одного имени") << " вернула false";
  EXPECT_FALSE(std::filesystem::exists("first.bin"))
      << Name("Extract", "список из одного имени")
      << " распаковала файл, которого в списке не было: пропускать его должна"
         " SkipFileData";
  EXPECT_TRUE(support::BytesEqual(support::ReadFile("second.bin"), second))
      << Name("Extract", "список из одного имени")
      << " распаковала выбранный файл неверно";
}

TEST_F(L0Core, ExtractSurvivesOneBitError) {
  const ref::Bytes content = support::Pattern(200, 101);
  const std::vector<ref::Item> items = {{"one.bin", content}};
  const ref::Bytes clean = ref::BuildArchive(72, 64, items);
  const std::vector<std::uint64_t> flips = support::Pick(clean.size() * 8, 40, 6);
  for (std::uint64_t slot = 0; slot < flips.size(); ++slot) {
    ref::Bytes broken = clean;
    support::FlipBit(broken, flips[slot]);
    support::WriteFile("archive.haf", broken);
    std::filesystem::remove("one.bin");
    ASSERT_TRUE(core_logic::Extract(MakeOptions("archive.haf", {}, 72, 64)))
        << Name("Extract", "одна ошибка в бите " + std::to_string(flips[slot]))
        << " не справилась с одиночной ошибкой в архиве";
    EXPECT_TRUE(support::BytesEqual(support::ReadFile("one.bin"), content))
        << Name("Extract", "одна ошибка в бите " + std::to_string(flips[slot]))
        << " распаковала файл неверно";
  }
}

TEST_F(L0Core, ExtractRefusesBadArchive) {
  EXPECT_FALSE(core_logic::Extract(MakeOptions("missing.haf", {}, 72, 64)))
      << Name("Extract", "несуществующий архив") << " вернула true";
  ref::Bytes params = ref::Number(10, 2);
  ref::Append(params, ref::Number(4, 2));
  support::WriteFile("bad.haf", ref::EncodeSection(params, 8, 4));
  EXPECT_FALSE(core_logic::Extract(MakeOptions("bad.haf", {}, 72, 64)))
      << Name("Extract", "архив с несогласованной парой параметров")
      << " вернула true";
  ref::Bytes cut = ref::BuildArchive(72, 64, {{"one.bin", support::Pattern(50, 103)}});
  cut.resize(cut.size() - 1);
  support::WriteFile("cut.haf", cut);
  EXPECT_FALSE(core_logic::Extract(MakeOptions("cut.haf", {}, 72, 64)))
      << Name("Extract", "обрезанный архив") << " вернула true";
}

TEST_F(L0Core, List) {
  const std::vector<ref::Item> items = {{"first.bin", support::Pattern(90, 107)},
                                        {"second.bin", support::Pattern(0, 109)},
                                        {"third.bin", support::Pattern(200, 113)}};
  support::WriteFile("archive.haf", ref::BuildArchive(72, 64, items));
  ::testing::internal::CaptureStdout();
  const bool ok = core_logic::List(MakeOptions("archive.haf", {}, 72, 64));
  const std::string output = ::testing::internal::GetCapturedStdout();
  ASSERT_TRUE(ok) << Name("List", "архив из трёх файлов") << " вернула false";
  EXPECT_EQ(output, "first.bin\nsecond.bin\nthird.bin\n")
      << Name("List", "архив из трёх файлов")
      << " напечатала не те имена или не в том порядке";
  EXPECT_FALSE(core_logic::List(MakeOptions("missing.haf", {}, 72, 64)))
      << Name("List", "несуществующий архив") << " вернула true";
}

TEST_F(L0Core, Append) {
  const ref::Bytes first = support::Pattern(70, 127);
  const ref::Bytes second = support::Pattern(130, 131);
  PutSource("second.bin", second);
  // Архив сделан парой (8, 4): Append обязана дописывать теми параметрами,
  // которые записаны в архиве, а не теми, что пришли в options.
  support::WriteFile("archive.haf", ref::BuildArchive(8, 4, {{"first.bin", first}}));
  ASSERT_TRUE(core_logic::Append(MakeOptions("archive.haf", {"second.bin"}, 72, 64)))
      << Name("Append", "\"second.bin\"") << " вернула false";
  const std::vector<ref::Item> items = {{"first.bin", first}, {"second.bin", second}};
  EXPECT_TRUE(support::BytesEqual(Archive("archive.haf"),
                                  ref::BuildArchive(8, 4, items)))
      << Name("Append", "\"second.bin\"")
      << " дописала запись не теми параметрами или не в конец архива";
  EXPECT_FALSE(core_logic::Append(MakeOptions("missing.haf", {"second.bin"}, 72, 64)))
      << Name("Append", "несуществующий архив") << " вернула true";
}

TEST_F(L0Core, CopyFiles) {
  const ref::Bytes first = support::Pattern(70, 137);
  const ref::Bytes second = support::Pattern(130, 139);
  const std::vector<ref::Item> items = {{"first.bin", first}, {"second.bin", second}};
  support::WriteFile("archive.haf", ref::BuildArchive(8, 4, items));
  {
    std::ifstream in("archive.haf", std::ios::binary);
    int block_bits = 0;
    int data_bits = 0;
    ASSERT_TRUE(storage::ReadParams(in, block_bits, data_bits));
    std::ofstream out("copy.bin", std::ios::binary);
    ASSERT_TRUE(core_logic::CopyFiles(in, block_bits, data_bits, out, 72, 64,
                                      {"first.bin"}))
        << Name("CopyFiles", "пропустить \"first.bin\"") << " вернула false";
  }
  ref::Bytes expected =
      ref::EncodeSection(ref::RawHeader("second.bin", second.size()), 72, 64);
  ref::Append(expected, ref::EncodeSection(ref::FromString("second.bin"), 72, 64));
  ref::Append(expected, ref::EncodeSection(second, 72, 64));
  EXPECT_TRUE(support::BytesEqual(Archive("copy.bin"), expected))
      << Name("CopyFiles", "пропустить \"first.bin\"")
      << " перенесла не те записи либо перекодировала их неверно";
}

TEST_F(L0Core, Delete) {
  const ref::Bytes first = support::Pattern(70, 149);
  const ref::Bytes second = support::Pattern(130, 151);
  const ref::Bytes third = support::Pattern(5, 157);
  const std::vector<ref::Item> items = {
      {"first.bin", first}, {"second.bin", second}, {"third.bin", third}};
  support::WriteFile("archive.haf", ref::BuildArchive(8, 4, items));
  ASSERT_TRUE(core_logic::Delete(MakeOptions("archive.haf", {"second.bin"}, 72, 64)))
      << Name("Delete", "\"second.bin\"") << " вернула false";
  const std::vector<ref::Item> left = {{"first.bin", first}, {"third.bin", third}};
  EXPECT_TRUE(support::BytesEqual(Archive("archive.haf"),
                                  ref::BuildArchive(8, 4, left)))
      << Name("Delete", "\"second.bin\"")
      << " оставила в архиве не те записи либо сменила параметры архива";
  EXPECT_FALSE(std::filesystem::exists("archive.haf.tmp"))
      << Name("Delete", "\"second.bin\"")
      << " не убрала временный файл: он должен переехать на место архива";
  EXPECT_FALSE(core_logic::Delete(MakeOptions("missing.haf", {"a"}, 72, 64)))
      << Name("Delete", "несуществующий архив") << " вернула true";
}

TEST_F(L0Core, AppendArchive) {
  const ref::Bytes content = support::Pattern(100, 163);
  support::WriteFile("source.haf", ref::BuildArchive(8, 4, {{"one.bin", content}}));
  {
    std::ofstream out("merged.bin", std::ios::binary);
    ASSERT_TRUE(core_logic::AppendArchive(out, "source.haf", 72, 64))
        << Name("AppendArchive", "\"source.haf\"") << " вернула false";
  }
  ref::Bytes expected =
      ref::EncodeSection(ref::RawHeader("one.bin", content.size()), 72, 64);
  ref::Append(expected, ref::EncodeSection(ref::FromString("one.bin"), 72, 64));
  ref::Append(expected, ref::EncodeSection(content, 72, 64));
  EXPECT_TRUE(support::BytesEqual(Archive("merged.bin"), expected))
      << Name("AppendArchive", "\"source.haf\"")
      << " перенесла записи чужого архива неверно: секцию параметров переносить"
         " не нужно, а данные надо перекодировать в параметры приёмника";
  std::ofstream out("nothing.bin", std::ios::binary);
  EXPECT_FALSE(core_logic::AppendArchive(out, "missing.haf", 72, 64))
      << Name("AppendArchive", "несуществующий архив") << " вернула true";
}

TEST_F(L0Core, Concatenate) {
  const ref::Bytes first = support::Pattern(70, 167);
  const ref::Bytes second = support::Pattern(130, 173);
  support::WriteFile("left.haf", ref::BuildArchive(8, 4, {{"first.bin", first}}));
  support::WriteFile("right.haf", ref::BuildArchive(16, 11, {{"second.bin", second}}));
  ASSERT_TRUE(core_logic::Concatenate(
      MakeOptions("all.haf", {"left.haf", "right.haf"}, 72, 64)))
      << Name("Concatenate", "два архива") << " вернула false";
  const std::vector<ref::Item> items = {{"first.bin", first}, {"second.bin", second}};
  EXPECT_TRUE(support::BytesEqual(Archive("all.haf"),
                                  ref::BuildArchive(72, 64, items)))
      << Name("Concatenate", "два архива")
      << " склеила архивы неверно: на выходе должен получиться архив с"
         " параметрами из options и всеми записями подряд";
  EXPECT_FALSE(core_logic::Concatenate(MakeOptions("bad.haf", {"missing.haf"}, 72, 64)))
      << Name("Concatenate", "несуществующий архив") << " вернула true";
}

TEST_F(L0Core, RunDispatchesEveryCommand) {
  const ref::Bytes content = support::Pattern(64, 179);
  PutSource("one.bin", content);

  parser::Options create = MakeOptions("archive.haf", {"one.bin"}, 72, 64);
  create.is_create_ = true;
  ASSERT_TRUE(core_logic::Run(create))
      << Name("Run", "is_create_") << " вернула false";
  EXPECT_TRUE(support::BytesEqual(Archive("archive.haf"),
                                  ref::BuildArchive(72, 64, {{"one.bin", content}})))
      << Name("Run", "is_create_") << " вызвала не Create";

  parser::Options list = MakeOptions("archive.haf", {}, 72, 64);
  list.is_list_ = true;
  ::testing::internal::CaptureStdout();
  const bool listed = core_logic::Run(list);
  const std::string output = ::testing::internal::GetCapturedStdout();
  EXPECT_TRUE(listed) << Name("Run", "is_list_") << " вернула false";
  EXPECT_EQ(output, "one.bin\n") << Name("Run", "is_list_") << " вызвала не List";

  std::filesystem::remove("one.bin");
  parser::Options extract = MakeOptions("archive.haf", {}, 72, 64);
  extract.is_extract_ = true;
  ASSERT_TRUE(core_logic::Run(extract))
      << Name("Run", "is_extract_") << " вернула false";
  EXPECT_TRUE(support::BytesEqual(support::ReadFile("one.bin"), content))
      << Name("Run", "is_extract_") << " вызвала не Extract";

  const ref::Bytes extra = support::Pattern(10, 181);
  PutSource("two.bin", extra);
  parser::Options append = MakeOptions("archive.haf", {"two.bin"}, 72, 64);
  append.is_append_ = true;
  ASSERT_TRUE(core_logic::Run(append))
      << Name("Run", "is_append_") << " вернула false";
  EXPECT_TRUE(support::BytesEqual(
      Archive("archive.haf"),
      ref::BuildArchive(72, 64, {{"one.bin", content}, {"two.bin", extra}})))
      << Name("Run", "is_append_") << " вызвала не Append";

  parser::Options remove = MakeOptions("archive.haf", {"one.bin"}, 72, 64);
  remove.is_delete_ = true;
  ASSERT_TRUE(core_logic::Run(remove))
      << Name("Run", "is_delete_") << " вернула false";
  EXPECT_TRUE(support::BytesEqual(Archive("archive.haf"),
                                  ref::BuildArchive(72, 64, {{"two.bin", extra}})))
      << Name("Run", "is_delete_") << " вызвала не Delete";

  parser::Options concatenate = MakeOptions("all.haf", {"archive.haf"}, 72, 64);
  concatenate.is_concatenate_ = true;
  ASSERT_TRUE(core_logic::Run(concatenate))
      << Name("Run", "is_concatenate_") << " вернула false";
  EXPECT_TRUE(support::BytesEqual(Archive("all.haf"),
                                  ref::BuildArchive(72, 64, {{"two.bin", extra}})))
      << Name("Run", "is_concatenate_") << " вызвала не Concatenate";
}

TEST_F(L0Core, RunWithoutCommand) {
  EXPECT_FALSE(core_logic::Run(MakeOptions("archive.haf", {}, 72, 64)))
      << Name("Run", "ни одной команды")
      << " вернула true, хотя делать было нечего";
}

// Ветки отказа операций: без них правка `return false` на `return true` внутри
// обработки ошибки проходит незамеченной — операция рапортует об успехе, а на
// диске остаётся испорченный архив.

TEST_F(L0Core, ListRefusesBadArchive) {
  ref::Bytes params = ref::Number(10, 2);
  ref::Append(params, ref::Number(4, 2));
  support::WriteFile("bad.haf", ref::EncodeSection(params, 8, 4));
  ::testing::internal::CaptureStdout();
  const bool bad = core_logic::List(MakeOptions("bad.haf", {}, 72, 64));
  ::testing::internal::GetCapturedStdout();
  EXPECT_FALSE(bad) << Name("List", "архив с несогласованной парой параметров")
                    << " вернула true: ReadParams такую пару отвергла, а List"
                       " этот ответ потеряла";

  // Пара (8, 4): один блок — один байт архива. Секция параметров занимает
  // первые 8 байт, дальше идёт заголовок первой записи; два флипа в его первом
  // байте дают неисправимую ошибку, и ReadFileHeader возвращает false.
  ref::Bytes archive = ref::BuildArchive(8, 4, {{"one.bin", support::Pattern(50, 181)}});
  support::FlipBit(archive, 64);
  support::FlipBit(archive, 65);
  support::WriteFile("broken.haf", archive);
  ::testing::internal::CaptureStdout();
  const bool broken = core_logic::List(MakeOptions("broken.haf", {}, 72, 64));
  ::testing::internal::GetCapturedStdout();
  EXPECT_FALSE(broken)
      << Name("List", "две ошибки в заголовке первой записи")
      << " вернула true: ReadFileHeader такой заголовок прочитать не смогла";
}

TEST_F(L0Core, DeleteRefusesBrokenArchive) {
  const ref::Bytes first = support::Pattern(70, 183);
  const ref::Bytes second = support::Pattern(130, 187);
  const std::vector<ref::Item> items = {{"first.bin", first}, {"second.bin", second}};
  // Пара (8, 4): один блок — ровно один байт архива, значит два флипа в
  // последнем байте дают неисправимую ошибку в блоке данных второго файла.
  ref::Bytes archive = ref::BuildArchive(8, 4, items);
  const std::uint64_t last = (archive.size() - 1) * 8;
  support::FlipBit(archive, last);
  support::FlipBit(archive, last + 1);
  support::WriteFile("archive.haf", archive);

  EXPECT_FALSE(core_logic::Delete(MakeOptions("archive.haf", {"first.bin"}, 72, 64)))
      << Name("Delete", "в данных оставшегося файла две ошибки")
      << " вернула true: CopyFiles перенести запись не смогла, и этот ответ"
         " нужно передать наверх, а не подменять архив недописанным файлом";
  EXPECT_TRUE(support::BytesEqual(Archive("archive.haf"), archive))
      << Name("Delete", "в данных оставшегося файла две ошибки")
      << " всё-таки заменила архив результатом неудавшегося копирования";
}
