// Слой L3: разбор командной строки целиком, через заголовок parser.h.

#include <cstdint>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "parser.h"
#include "support.h"

namespace {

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

TEST(L3Parser, TypicalCommandLines) {
  struct Case {
    std::vector<std::string> args;
    std::string archive;
    std::vector<std::string> files;
    int block;
    int data;
  };
  const std::vector<Case> cases = {
      {{"-c", "-f", "a.haf", "x.txt"}, "a.haf", {"x.txt"}, 72, 64},
      {{"--create", "--file=a.haf", "x.txt", "y.txt"},
       "a.haf",
       {"x.txt", "y.txt"},
       72,
       64},
      {{"x.txt", "-c", "y.txt", "--file=a.haf"},
       "a.haf",
       {"x.txt", "y.txt"},
       72,
       64},
      {{"-l", "--file=a.haf"}, "a.haf", {}, 72, 64},
      {{"-c", "--file=a.haf", "--block=16", "--data=11", "x.txt"},
       "a.haf",
       {"x.txt"},
       16,
       11},
      {{"-A", "-f", "all.haf", "one.haf", "two.haf"},
       "all.haf",
       {"one.haf", "two.haf"},
       72,
       64},
      {{"-f", "a.haf", "-f", "b.haf", "-x"}, "b.haf", {}, 72, 64},
  };
  for (std::uint64_t index = 0; index < cases.size(); ++index) {
    Argv argv(cases[index].args);
    parser::Options options;
    ASSERT_TRUE(parser::ParseArgs(argv.count(), argv.data(), options))
        << "parser::ParseArgs отвергла командную строку \"" << argv.Text() << "\"";
    EXPECT_EQ(options.archive_name_, cases[index].archive)
        << "parser::ParseArgs на \"" << argv.Text()
        << "\" неверно разобрала имя архива";
    EXPECT_EQ(options.file_names_, cases[index].files)
        << "parser::ParseArgs на \"" << argv.Text()
        << "\" неверно собрала список файлов";
    EXPECT_EQ(options.block_bits_, cases[index].block)
        << "parser::ParseArgs на \"" << argv.Text()
        << "\" неверно разобрала --block";
    EXPECT_EQ(options.data_bits_, cases[index].data)
        << "parser::ParseArgs на \"" << argv.Text()
        << "\" неверно разобрала --data";
  }
}

TEST(L3Parser, RejectedCommandLines) {
  const std::vector<std::vector<std::string>> wrong = {
      {},
      {"-c"},
      {"-f", "a.haf"},
      {"-c", "-l", "-f", "a.haf"},
      {"-c", "-f"},
      {"-c", "-f", "a.haf", "--block=10", "--data=4"},
      {"-c", "-f", "a.haf", "--block=72", "--data=63"},
      {"-c", "-f", "a.haf", "--block=abc"},
      {"-c", "-f", "a.haf", "-q"},
      {"-c", "-f", "a.haf", "--files=b.txt"},
      {"-c", "--file=", "x.txt"},
  };
  for (std::uint64_t index = 0; index < wrong.size(); ++index) {
    Argv argv(wrong[index]);
    parser::Options options;
    EXPECT_FALSE(parser::ParseArgs(argv.count(), argv.data(), options))
        << "parser::ParseArgs приняла командную строку \"" << argv.Text()
        << "\", которую должна была отвергнуть";
  }
}

TEST(L3Parser, EveryValidPairIsAccepted) {
  const std::vector<std::pair<int, int>> pairs = support::AllPairs();
  for (std::uint64_t index = 0; index < pairs.size(); ++index) {
    const std::string block = std::to_string(pairs[index].first);
    const std::string data = std::to_string(pairs[index].second);
    Argv argv({"-c", "-f", "a.haf", "--block=" + block, "--data=" + data});
    parser::Options options;
    EXPECT_TRUE(parser::ParseArgs(argv.count(), argv.data(), options))
        << "parser::ParseArgs отвергла согласованную пару параметров: \""
        << argv.Text() << "\"";
  }
  for (int data_bits = 1; data_bits <= 60; ++data_bits) {
    const int right = ref::BlockBitsFor(data_bits);
    Argv argv({"-c", "-f", "a.haf", "--block=" + std::to_string(right + 1),
               "--data=" + std::to_string(data_bits)});
    parser::Options options;
    EXPECT_FALSE(parser::ParseArgs(argv.count(), argv.data(), options))
        << "parser::ParseArgs приняла несогласованную пару параметров: \""
        << argv.Text() << "\"";
  }
}
