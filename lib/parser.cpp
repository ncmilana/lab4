#include "parser.h"

#include <cctype>
#include <string>
#include <vector>

#include "hamming.h"

namespace parser {
    bool ParseCommand(const std::string& arg, Options& options) {
    if (arg == "-c" || arg == "--create") {
        options.is_create_ = true;
    } else if (arg == "-l" || arg == "--list") {
        options.is_list_ = true;
    } else if (arg == "-x" || arg == "--extract") {
        options.is_extract_ = true;
    } else if (arg == "-a" || arg == "--append") {
        options.is_append_ = true;
    } else if (arg == "-d" || arg == "--delete") {
        options.is_delete_ = true;
    } else if (arg == "-A" || arg == "--concatenate") {
        options.is_concatenate_ = true;
    } else {
        return false;
    }
    return true;
    }

    bool ParseNumber(const std::string& text, int& number) {
        if (text.empty() || text.size() > 9) {
            return false;
        }

        int result = 0;
        for (char symbol : text) {
            if (!std::isdigit(static_cast<unsigned char>(symbol))) {
                return false;
            }
            result = result * 10 + (symbol - '0');
        }
        number = result;
        return true;
    }

    bool TakeValue(const std::string& arg, const std::string& prefix, std::string& value) {
        int arg_size = static_cast<int>(arg.size());
        int prefix_size = static_cast<int>(prefix.size());

        if (arg_size < prefix_size) {
            return false;
        }
        for (int i = 0; i < prefix_size; ++i) {
            if (arg[i] != prefix[i]) {
            return false;
            }
        }

        value = "";
        for (int i = prefix_size; i < arg_size; ++i) {
            value += arg[i];
        }
        return true;
    }

    bool ParseArgument(int argc, char** argv, int& index, Options& options) {
        std::string arg = argv[index];
        std::string value;

        if (ParseCommand(arg, options)) {
            return true;
        }
        if (arg == "-f" || arg == "--file") {
            if (index + 1 >= argc) {
            return false;
            }
            ++index;
            options.archive_name_ = argv[index];
            return true;
        }
        
        if (TakeValue(arg, "--file=", value)) {
            options.archive_name_ = value;
            return true;
        }
        if (TakeValue(arg, "--block=", value)) {
            return ParseNumber(value, options.block_bits_);
        }
        if (TakeValue(arg, "--data=", value)) {
            return ParseNumber(value, options.data_bits_);
        }
        if (arg[0] == '-') {
            return false;
        }
        options.file_names_.push_back(arg);
        return true;
    }

    int CountCommands(const Options& options) {
        int count = 0;
        if (options.is_create_) {
            ++count;
        }
        if (options.is_list_) {
            ++count;
        }
        if (options.is_extract_) {
            ++count;
        }
        if (options.is_append_) {
            ++count;
        }
        if (options.is_delete_) {
            ++count;
        }
        if (options.is_concatenate_) {
            ++count;
        }
        return count;
    }

    bool ParseArgs(int argc, char** argv, Options& options) {
        for (int index = 1; index < argc; ++index) {
            if (!ParseArgument(argc, argv, index, options)) {
            return false;
            }
        }
        return CountCommands(options) == 1 && !options.archive_name_.empty() &&
                hamming::IsValidBlock(options.block_bits_, options.data_bits_);
        }
    
}  // namespace parser

