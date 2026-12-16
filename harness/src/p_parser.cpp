// Слой L0 для lib/parser.cpp: каждая функция файла проверяется по отдельности.
//
// Файл лабы подключается прямо в эту единицу трансляции: ParseCommand,
// ParseNumber, TakeValue, ParseArgument и CountCommands не объявлены в
// parser.h.

#include <cstdint>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "support.h"

#include "parser.cpp"  // NOLINT(bugprone-suspicious-include)

namespace {

std::string Name(const std::string& function, const std::string& arguments) {
  return "функция " + function + "(" + arguments + ")";
}

const char* const kFlagNames[] = {"is_create_", "is_list_", "is_extract_",
                                  "is_append_", "is_delete_", "is_concatenate_"};

std::vector<bool> Flags(const parser::Options& options) {
  return {options.is_create_,  options.is_list_,   options.is_extract_,
          options.is_append_,  options.is_delete_, options.is_concatenate_};
}

void SetFlag(parser::Options& options, int index, bool value) {
  if (index == 0) {
    options.is_create_ = value;
  } else if (index == 1) {
    options.is_list_ = value;
  } else if (index == 2) {
    options.is_extract_ = value;
  } else if (index == 3) {
    options.is_append_ = value;
  } else if (index == 4) {
    options.is_delete_ = value;
  } else {
    options.is_concatenate_ = value;
  }
}

// Массив argv из вектора строк. Первый элемент — имя программы: лаба начинает
// разбор с индекса 1.
class Argv {
 public:
  explicit Argv(const std::vector<std::string>& args) : storage_(args) {
    storage_.insert(storage_.begin(), "hamarc");
    for (std::uint64_t index = 0; index < storage_.size(); ++index) {
      pointers_.push_back(const_cast<char*>(storage_[index].c_str()));
    }
    pointers_.push_back(nullptr);
  }

  char** data() { return pointers_.data(); }
  int count() const { return static_cast<int>(storage_.size()); }

  std::string Text() const {
    std::string text;
    for (std::uint64_t index = 1; index < storage_.size(); ++index) {
      text += (index == 1 ? "" : " ");
      text += storage_[index];
    }
    return text;
  }

 private:
  std::vector<std::string> storage_;
  std::vector<char*> pointers_;
};

}  // namespace

TEST(L0Parser, Defaults) {
  const parser::Options options;
  const std::vector<bool> flags = Flags(options);
  for (std::uint64_t index = 0; index < flags.size(); ++index) {
    EXPECT_FALSE(flags[index])
        << "поле Options::" << kFlagNames[index]
        << " по умолчанию должно быть false";
  }
  EXPECT_EQ(options.block_bits_, 72)
      << "поле Options::block_bits_ по умолчанию должно быть 72";
  EXPECT_EQ(options.data_bits_, 64)
      << "поле Options::data_bits_ по умолчанию должно быть 64";
  EXPECT_TRUE(options.archive_name_.empty())
      << "поле Options::archive_name_ по умолчанию должно быть пустым";
  EXPECT_TRUE(options.file_names_.empty())
      << "поле Options::file_names_ по умолчанию должно быть пустым";
  EXPECT_TRUE(ref::ValidPair(options.block_bits_, options.data_bits_))
      << "пара параметров по умолчанию не является корректной парой кода"
         " Хэмминга: с ней не пройдёт ни один запуск без --block и --data";
}

TEST(L0Parser, ParseCommand) {
  const std::vector<std::pair<std::string, int>> table = {
      {"-c", 0}, {"--create", 0},      {"-l", 1}, {"--list", 1},
      {"-x", 2}, {"--extract", 2},     {"-a", 3}, {"--append", 3},
      {"-d", 4}, {"--delete", 4},      {"-A", 5}, {"--concatenate", 5}};
  for (std::uint64_t index = 0; index < table.size(); ++index) {
    parser::Options options;
    ASSERT_TRUE(parser::ParseCommand(table[index].first, options))
        << Name("ParseCommand", "\"" + table[index].first + "\"")
        << " не узнала команду";
    const std::vector<bool> flags = Flags(options);
    for (std::uint64_t slot = 0; slot < flags.size(); ++slot) {
      const bool expected = static_cast<int>(slot) == table[index].second;
      EXPECT_EQ(flags[slot], expected)
          << Name("ParseCommand", "\"" + table[index].first + "\"")
          << " выставила поле " << kFlagNames[slot] << " в "
          << (flags[slot] ? "true" : "false") << ", ожидалось "
          << (expected ? "true" : "false");
    }
  }
}

TEST(L0Parser, ParseCommandRejectsEverythingElse) {
  const std::vector<std::string> wrong = {"-C",     "--Create", "create", "c",
                                          "--crea", "-cx",      "",       "-f",
                                          "--file", "--list=",  "-L",     "-X"};
  for (std::uint64_t index = 0; index < wrong.size(); ++index) {
    parser::Options options;
    EXPECT_FALSE(parser::ParseCommand(wrong[index], options))
        << Name("ParseCommand", "\"" + wrong[index] + "\"")
        << " приняла то, что командой не является";
    const std::vector<bool> flags = Flags(options);
    for (std::uint64_t slot = 0; slot < flags.size(); ++slot) {
      EXPECT_FALSE(flags[slot])
          << Name("ParseCommand", "\"" + wrong[index] + "\"")
          << " всё-таки выставила поле " << kFlagNames[slot];
    }
  }
}

TEST(L0Parser, ParseNumber) {
  const std::vector<std::pair<std::string, int>> good = {
      {"0", 0},   {"1", 1},        {"9", 9},        {"10", 10},
      {"72", 72}, {"000123", 123}, {"999999999", 999999999}};
  for (std::uint64_t index = 0; index < good.size(); ++index) {
    int number = -1;
    ASSERT_TRUE(parser::ParseNumber(good[index].first, number))
        << Name("ParseNumber", "\"" + good[index].first + "\"")
        << " отказалась разбирать число";
    EXPECT_EQ(number, good[index].second)
        << Name("ParseNumber", "\"" + good[index].first + "\"")
        << " вернула неверное значение";
  }
  const std::vector<std::string> bad = {"",   " 1", "1 ", "+1",  "-1",  "1a",
                                        "a1", "7.5", "1234567890", "0x10"};
  for (std::uint64_t index = 0; index < bad.size(); ++index) {
    int number = 4242;
    EXPECT_FALSE(parser::ParseNumber(bad[index], number))
        << Name("ParseNumber", "\"" + bad[index] + "\"")
        << " приняла то, что числом не является (допускаются только цифры, не"
           " длиннее 9 знаков)";
    EXPECT_EQ(number, 4242)
        << Name("ParseNumber", "\"" + bad[index] + "\"")
        << " испортила выходное значение, хотя разбор не удался";
  }
}

TEST(L0Parser, TakeValue) {
  std::string value = "мусор";
  ASSERT_TRUE(parser::TakeValue("--file=archive.haf", "--file=", value))
      << Name("TakeValue", "\"--file=archive.haf\", \"--file=\"")
      << " не узнала префикс";
  EXPECT_EQ(value, "archive.haf")
      << Name("TakeValue", "\"--file=archive.haf\", \"--file=\"")
      << " вырезала не ту часть аргумента";

  ASSERT_TRUE(parser::TakeValue("--file=", "--file=", value))
      << Name("TakeValue", "\"--file=\", \"--file=\"")
      << " не узнала префикс без значения";
  EXPECT_EQ(value, "")
      << Name("TakeValue", "\"--file=\", \"--file=\"")
      << " вернула непустое значение";

  const std::vector<std::string> wrong = {"--fil", "-file=x", "x--file=y",
                                          "--files=x", "", "--fil=x"};
  for (std::uint64_t index = 0; index < wrong.size(); ++index) {
    std::string result = "не трогать";
    EXPECT_FALSE(parser::TakeValue(wrong[index], "--file=", result))
        << Name("TakeValue", "\"" + wrong[index] + "\", \"--file=\"")
        << " приняла аргумент с другим префиксом";
  }
  ASSERT_TRUE(parser::TakeValue("--block=72", "--block=", value))
      << Name("TakeValue", "\"--block=72\", \"--block=\"")
      << " не узнала префикс";
  EXPECT_EQ(value, "72")
      << Name("TakeValue", "\"--block=72\", \"--block=\"")
      << " вырезала не ту часть аргумента";
}

TEST(L0Parser, ParseArgumentTakesArchiveName) {
  Argv argv({"-f", "archive.haf"});
  parser::Options options;
  int index = 1;
  ASSERT_TRUE(parser::ParseArgument(argv.count(), argv.data(), index, options))
      << Name("ParseArgument", "\"-f archive.haf\"") << " вернула false";
  EXPECT_EQ(options.archive_name_, "archive.haf")
      << Name("ParseArgument", "\"-f archive.haf\"")
      << " не взяла имя архива из следующего аргумента";
  EXPECT_EQ(index, 2)
      << Name("ParseArgument", "\"-f archive.haf\"")
      << " не сдвинула индекс на съеденный аргумент: следующий разбор начнётся"
         " не с того места";

  Argv missing({"--file"});
  parser::Options other;
  int other_index = 1;
  EXPECT_FALSE(parser::ParseArgument(missing.count(), missing.data(), other_index,
                                     other))
      << Name("ParseArgument", "\"--file\" без значения")
      << " вернула true, хотя значения за ключом нет";
}

TEST(L0Parser, ParseArgumentTakesInlineValues) {
  struct Case {
    std::string arg;
    std::string archive;
    int block;
    int data;
  };
  const std::vector<Case> cases = {
      {"--file=a.haf", "a.haf", 72, 64},
      {"--block=8", "", 8, 64},
      {"--data=4", "", 72, 4},
  };
  for (std::uint64_t slot = 0; slot < cases.size(); ++slot) {
    Argv argv({cases[slot].arg});
    parser::Options options;
    int index = 1;
    ASSERT_TRUE(parser::ParseArgument(argv.count(), argv.data(), index, options))
        << Name("ParseArgument", "\"" + cases[slot].arg + "\"")
        << " вернула false";
    EXPECT_EQ(options.archive_name_, cases[slot].archive)
        << Name("ParseArgument", "\"" + cases[slot].arg + "\"")
        << " неверно заполнила archive_name_";
    EXPECT_EQ(options.block_bits_, cases[slot].block)
        << Name("ParseArgument", "\"" + cases[slot].arg + "\"")
        << " неверно заполнила block_bits_";
    EXPECT_EQ(options.data_bits_, cases[slot].data)
        << Name("ParseArgument", "\"" + cases[slot].arg + "\"")
        << " неверно заполнила data_bits_";
    EXPECT_EQ(index, 1)
        << Name("ParseArgument", "\"" + cases[slot].arg + "\"")
        << " сдвинула индекс, хотя значение было в том же аргументе";
  }
}

TEST(L0Parser, ParseArgumentCollectsFileNames) {
  Argv argv({"first.txt"});
  parser::Options options;
  int index = 1;
  ASSERT_TRUE(parser::ParseArgument(argv.count(), argv.data(), index, options))
      << Name("ParseArgument", "\"first.txt\"") << " вернула false";
  ASSERT_EQ(options.file_names_.size(), 1u)
      << Name("ParseArgument", "\"first.txt\"")
      << " не положила имя файла в file_names_";
  EXPECT_EQ(options.file_names_[0], "first.txt")
      << Name("ParseArgument", "\"first.txt\"") << " положила не то имя";
  EXPECT_TRUE(options.archive_name_.empty())
      << Name("ParseArgument", "\"first.txt\"")
      << " приняла имя файла за имя архива";
}

TEST(L0Parser, ParseArgumentRejectsUnknownKeys) {
  const std::vector<std::string> wrong = {"-z", "--unknown", "--block", "--data",
                                          "-", "--block=x", "--data=99x"};
  for (std::uint64_t slot = 0; slot < wrong.size(); ++slot) {
    Argv argv({wrong[slot]});
    parser::Options options;
    int index = 1;
    EXPECT_FALSE(parser::ParseArgument(argv.count(), argv.data(), index, options))
        << Name("ParseArgument", "\"" + wrong[slot] + "\"")
        << " приняла неизвестный ключ: всё, что начинается с минуса и не"
           " разобрано, обязано быть ошибкой";
  }
}

TEST(L0Parser, CountCommands) {
  for (int mask = 0; mask < 64; ++mask) {
    parser::Options options;
    int expected = 0;
    std::string text;
    for (int bit = 0; bit < 6; ++bit) {
      const bool value = ((mask >> bit) & 1) != 0;
      SetFlag(options, bit, value);
      if (value) {
        ++expected;
        text += std::string(text.empty() ? "" : ", ") + kFlagNames[bit];
      }
    }
    EXPECT_EQ(parser::CountCommands(options), expected)
        << Name("CountCommands", text.empty() ? "ни одной команды" : text)
        << " насчитала неверное число команд";
  }
}

TEST(L0Parser, ParseArgsAcceptsWholeCommandLine) {
  Argv argv({"--create", "--file=archive.haf", "a.txt", "b.txt"});
  parser::Options options;
  ASSERT_TRUE(parser::ParseArgs(argv.count(), argv.data(), options))
      << Name("ParseArgs", "\"" + argv.Text() + "\"") << " вернула false";
  EXPECT_TRUE(options.is_create_)
      << Name("ParseArgs", "\"" + argv.Text() + "\"")
      << " не выставила is_create_";
  EXPECT_EQ(options.archive_name_, "archive.haf")
      << Name("ParseArgs", "\"" + argv.Text() + "\"")
      << " неверно разобрала имя архива";
  ASSERT_EQ(options.file_names_.size(), 2u)
      << Name("ParseArgs", "\"" + argv.Text() + "\"")
      << " собрала неверное число имён файлов";
  EXPECT_EQ(options.file_names_[0], "a.txt")
      << Name("ParseArgs", "\"" + argv.Text() + "\"")
      << " перепутала порядок имён файлов";
  EXPECT_EQ(options.file_names_[1], "b.txt")
      << Name("ParseArgs", "\"" + argv.Text() + "\"")
      << " перепутала порядок имён файлов";
}

TEST(L0Parser, ParseArgsRejectsWrongCommandCount) {
  const std::vector<std::vector<std::string>> wrong = {
      {"--file=a.haf"},
      {"--create", "--list", "--file=a.haf"},
      {"--create"},
      {"--create", "-f", ""},
      {"--create", "--file=a.haf", "--block=8"},
      {"--create", "--file=a.haf", "--data=4"},
      {"--create", "--file=a.haf", "--block=9", "--data=4"},
      {"--create", "--file=a.haf", "--block=0", "--data=0"},
  };
  for (std::uint64_t slot = 0; slot < wrong.size(); ++slot) {
    Argv argv(wrong[slot]);
    parser::Options options;
    EXPECT_FALSE(parser::ParseArgs(argv.count(), argv.data(), options))
        << Name("ParseArgs", "\"" + argv.Text() + "\"")
        << " приняла командную строку, которую должна была отвергнуть: нужна"
           " ровно одна команда, непустое имя архива и согласованная пара"
           " block/data";
  }
}

TEST(L0Parser, ParseArgsAcceptsEveryValidPair) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    Argv argv({"--create", "--file=a.haf",
               "--block=" + std::to_string(pairs[index].first),
               "--data=" + std::to_string(pairs[index].second)});
    parser::Options options;
    EXPECT_TRUE(parser::ParseArgs(argv.count(), argv.data(), options))
        << Name("ParseArgs", "\"" + argv.Text() + "\"")
        << " отвергла согласованную пару параметров";
    EXPECT_EQ(options.block_bits_, pairs[index].first)
        << Name("ParseArgs", "\"" + argv.Text() + "\"")
        << " неверно разобрала --block";
    EXPECT_EQ(options.data_bits_, pairs[index].second)
        << Name("ParseArgs", "\"" + argv.Text() + "\"")
        << " неверно разобрала --data";
  }
}

TEST(L0Parser, ParseArgsAcceptsEveryCommandAlone) {
  const std::vector<std::pair<std::string, int>> table = {
      {"--create", 0}, {"--list", 1},   {"--extract", 2},
      {"--append", 3}, {"--delete", 4}, {"--concatenate", 5}};
  for (std::uint64_t index = 0; index < table.size(); ++index) {
    Argv argv({table[index].first, "-f", "a.haf"});
    parser::Options options;
    ASSERT_TRUE(parser::ParseArgs(argv.count(), argv.data(), options))
        << Name("ParseArgs", "\"" + argv.Text() + "\"") << " вернула false";
    const std::vector<bool> flags = Flags(options);
    for (std::uint64_t slot = 0; slot < flags.size(); ++slot) {
      const bool expected = static_cast<int>(slot) == table[index].second;
      EXPECT_EQ(flags[slot], expected)
          << Name("ParseArgs", "\"" + argv.Text() + "\"") << " выставила поле "
          << kFlagNames[slot] << " неверно";
    }
    EXPECT_EQ(options.archive_name_, "a.haf")
        << Name("ParseArgs", "\"" + argv.Text() + "\"")
        << " не разобрала -f";
  }
}
