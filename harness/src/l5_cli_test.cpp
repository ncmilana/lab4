// Слой L5: запуск собранного бинарника hamarc. Проверяются коды возврата,
// вывод и то, что операции склеиваются между запусками.

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "support.h"

namespace {

const char* const kExe = HAMARC_EXE;

class L5Cli : public support::TempTest {
 protected:
  support::RunResult Call(const std::vector<std::string>& args) {
    std::vector<std::string> command;
    command.push_back(kExe);
    for (std::uint64_t index = 0; index < args.size(); ++index) {
      command.push_back(args[index]);
    }
    return support::Run(command, dir_);
  }
};

}  // namespace

TEST_F(L5Cli, CreateListExtract) {
  const ref::Bytes first = support::Pattern(support::Scale(700, 100), 349);
  const ref::Bytes second = support::AllByteValues();
  support::WriteFile(dir_ / "first.bin", first);
  support::WriteFile(dir_ / "second.bin", second);

  support::RunResult created =
      Call({"--create", "--file=archive.haf", "first.bin", "second.bin"});
  ASSERT_TRUE(created.exited_normally)
      << "hamarc не завершился нормально: " << created.command;
  ASSERT_EQ(created.code, 0)
      << "hamarc --create вернул код " << created.code << ", ожидался 0;"
      << " stderr: " << created.err;
  const std::vector<ref::Item> items = {{"first.bin", first},
                                        {"second.bin", second}};
  EXPECT_TRUE(support::BytesEqual(support::ReadFile(dir_ / "archive.haf"),
                                  ref::BuildArchive(72, 64, items)))
      << "hamarc --create собрал архив не байт в байт так, как эталон";

  support::RunResult listed = Call({"--list", "--file=archive.haf"});
  EXPECT_EQ(listed.code, 0)
      << "hamarc --list вернул код " << listed.code << ", ожидался 0";
  EXPECT_EQ(listed.out, "first.bin\nsecond.bin\n")
      << "hamarc --list напечатал не те имена";

  std::filesystem::remove(dir_ / "first.bin");
  std::filesystem::remove(dir_ / "second.bin");
  support::RunResult extracted = Call({"--extract", "--file=archive.haf"});
  EXPECT_EQ(extracted.code, 0)
      << "hamarc --extract вернул код " << extracted.code << ", ожидался 0;"
      << " stderr: " << extracted.err;
  EXPECT_TRUE(support::BytesEqual(support::ReadFile(dir_ / "first.bin"), first))
      << "hamarc --extract распаковал first.bin неверно";
  EXPECT_TRUE(support::BytesEqual(support::ReadFile(dir_ / "second.bin"), second))
      << "hamarc --extract распаковал second.bin неверно";
}

TEST_F(L5Cli, ShortOptionsAndCustomParameters) {
  const ref::Bytes content = support::Pattern(support::Scale(300, 60), 353);
  support::WriteFile(dir_ / "one.bin", content);
  support::RunResult created =
      Call({"-c", "-f", "archive.haf", "--block=16", "--data=11", "one.bin"});
  ASSERT_EQ(created.code, 0)
      << "hamarc -c с --block=16 --data=11 вернул код " << created.code
      << ", ожидался 0; stderr: " << created.err;
  EXPECT_TRUE(support::BytesEqual(support::ReadFile(dir_ / "archive.haf"),
                                  ref::BuildArchive(16, 11, {{"one.bin", content}})))
      << "hamarc -c собрал архив не с теми параметрами";
  std::filesystem::remove(dir_ / "one.bin");
  support::RunResult extracted = Call({"-x", "-f", "archive.haf"});
  EXPECT_EQ(extracted.code, 0)
      << "hamarc -x вернул код " << extracted.code << ", ожидался 0";
  EXPECT_TRUE(support::BytesEqual(support::ReadFile(dir_ / "one.bin"), content))
      << "hamarc -x распаковал файл неверно: параметры кода берутся из самого"
         " архива";
}

TEST_F(L5Cli, AppendDeleteConcatenate) {
  const ref::Bytes first = support::Pattern(200, 359);
  const ref::Bytes second = support::Pattern(50, 367);
  const ref::Bytes third = support::Pattern(90, 373);
  support::WriteFile(dir_ / "first.bin", first);
  support::WriteFile(dir_ / "second.bin", second);
  support::WriteFile(dir_ / "third.bin", third);

  ASSERT_EQ(Call({"-c", "-f", "left.haf", "first.bin"}).code, 0);
  ASSERT_EQ(Call({"-a", "-f", "left.haf", "second.bin"}).code, 0)
      << "hamarc --append вернул ненулевой код";
  EXPECT_TRUE(support::BytesEqual(
      support::ReadFile(dir_ / "left.haf"),
      ref::BuildArchive(72, 64, {{"first.bin", first}, {"second.bin", second}})))
      << "hamarc --append дописал запись неверно";

  ASSERT_EQ(Call({"-d", "-f", "left.haf", "first.bin"}).code, 0)
      << "hamarc --delete вернул ненулевой код";
  EXPECT_TRUE(support::BytesEqual(support::ReadFile(dir_ / "left.haf"),
                                  ref::BuildArchive(72, 64, {{"second.bin", second}})))
      << "hamarc --delete оставил в архиве не те записи";

  ASSERT_EQ(Call({"-c", "-f", "right.haf", "--block=8", "--data=4", "third.bin"}).code, 0);
  ASSERT_EQ(Call({"-A", "-f", "all.haf", "left.haf", "right.haf"}).code, 0)
      << "hamarc --concatenate вернул ненулевой код";
  EXPECT_TRUE(support::BytesEqual(
      support::ReadFile(dir_ / "all.haf"),
      ref::BuildArchive(72, 64, {{"second.bin", second}, {"third.bin", third}})))
      << "hamarc --concatenate склеил архивы неверно";
}

TEST_F(L5Cli, SurvivesOneBitErrorPerBlock) {
  const ref::Bytes content = support::Pattern(support::Scale(600, 100), 379);
  support::WriteFile(dir_ / "one.bin", content);
  ASSERT_EQ(Call({"-c", "-f", "archive.haf", "one.bin"}).code, 0);
  ref::Bytes broken = support::ReadFile(dir_ / "archive.haf");
  for (std::uint64_t bit = 13; bit < broken.size() * 8; bit += 72) {
    support::FlipBit(broken, bit);
  }
  support::WriteFile(dir_ / "archive.haf", broken);
  std::filesystem::remove(dir_ / "one.bin");
  support::RunResult extracted = Call({"-x", "-f", "archive.haf"});
  EXPECT_EQ(extracted.code, 0)
      << "hamarc -x не справился с одной ошибкой в каждом блоке архива;"
      << " stderr: " << extracted.err;
  EXPECT_TRUE(support::BytesEqual(support::ReadFile(dir_ / "one.bin"), content))
      << "hamarc -x восстановил файл неверно после одиночных ошибок";
}

TEST_F(L5Cli, BadArgumentsAreRejected) {
  const std::vector<std::vector<std::string>> wrong = {
      {},
      {"-c"},
      {"-f", "a.haf"},
      {"-c", "-l", "-f", "a.haf"},
      {"-c", "-f", "a.haf", "--block=10", "--data=4"},
      {"-c", "-f", "a.haf", "-q"},
  };
  for (std::uint64_t index = 0; index < wrong.size(); ++index) {
    support::RunResult result = Call(wrong[index]);
    EXPECT_EQ(result.code, 1)
        << "hamarc на неверных аргументах вернул код " << result.code
        << ", ожидался 1: " << result.command;
    EXPECT_NE(result.err.find("Invalid arguments"), std::string::npos)
        << "hamarc на неверных аргументах не напечатал в stderr \"Invalid"
           " arguments\": " << result.command;
  }
}

TEST_F(L5Cli, FailedOperationIsReported) {
  support::RunResult missing = Call({"-x", "-f", "missing.haf"});
  EXPECT_EQ(missing.code, 1)
      << "hamarc -x для несуществующего архива вернул код " << missing.code
      << ", ожидался 1";
  EXPECT_NE(missing.err.find("Operation failed"), std::string::npos)
      << "hamarc -x для несуществующего архива не напечатал в stderr"
         " \"Operation failed\"";

  const ref::Bytes content = support::Pattern(128, 383);
  ref::Bytes broken = ref::BuildArchive(72, 64, {{"one.bin", content}});
  const std::uint64_t data_start = (8 + 72 + 72) * 8;
  support::FlipBit(broken, data_start + 2);
  support::FlipBit(broken, data_start + 33);
  support::WriteFile(dir_ / "broken.haf", broken);
  support::RunResult result = Call({"-x", "-f", "broken.haf"});
  EXPECT_EQ(result.code, 1)
      << "hamarc -x на архиве с двумя ошибками в одном блоке вернул код "
      << result.code << ", ожидался 1";
  EXPECT_NE(result.err.find("Operation failed"), std::string::npos)
      << "hamarc -x на неисправимой порче не напечатал в stderr \"Operation"
         " failed\"";
}
