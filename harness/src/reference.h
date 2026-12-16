#pragma once

// Независимый эталон: расширенный код Хэмминга (SECDED) и формат архива,
// написанные заново по тому, что делает код лабы, но другой структурой.
// Заголовки лабы сюда не подключаются намеренно: тесты сравнивают байты лабы
// с байтами эталона, а не гоняют round-trip, в котором парный баг кодера и
// декодера гасит сам себя.
//
// Соглашения формата, вычитанные из lib/storage.cpp:
//   архив = [секция параметров, кодированная парой (8, 4)]
//           затем на каждый файл три секции подряд:
//             заголовок   = 2 байта длины имени + 8 байт размера, big-endian
//             имя         = байты имени
//             данные      = содержимое файла
//   секция = куски по data_bits байт; хвост дополняется нулями до data_bits;
//            каждый кусок превращается в block_bits байт кодером Хэмминга.
//   кусок  = 8 блоков: его 8 * data_bits бит режутся на 8 групп по data_bits
//            бит, каждая группа кодируется в блок из block_bits бит, биты
//            блоков склеиваются и собираются в байты по 8, старший бит первым.

#include <cstdint>
#include <string>
#include <vector>

namespace ref {

using Bytes = std::vector<std::uint8_t>;

// Биты блока по одному в байте, как это делает лаба.
using Bits = std::vector<std::uint8_t>;

bool IsPowerOfTwo(int value);

// Сколько бит в блоке при таком количестве бит данных. Считается перебором
// длины блока, а не формулой лабы: это другой способ прийти к тому же числу.
int BlockBitsFor(int data_bits);

int ParityBitsFor(int data_bits);

bool ValidPair(int block_bits, int data_bits);

// Позиции блока, несущие данные: всё, кроме нуля и степеней двойки.
std::vector<int> DataPositions(int block_bits);

Bits ToBits(const Bytes& bytes);
Bytes ToBytes(const Bits& bits);

Bits EncodeBlock(const Bits& data, int block_bits);
Bits BlockData(const Bits& block, int block_bits);

enum class Status { kClean, kCorrected, kBroken };

// Исправляет одиночную ошибку; при двойной возвращает kBroken.
Status FixBlock(Bits& block);

Bytes EncodeChunk(const Bytes& chunk, int block_bits, int data_bits);
bool DecodeChunk(const Bytes& chunk, int block_bits, int data_bits, Bytes& data);

// Полная секция: хвост дополняется нулями.
Bytes EncodeSection(const Bytes& data, int block_bits, int data_bits);
bool DecodeSection(const Bytes& encoded, std::uint64_t size, int block_bits,
                   int data_bits, Bytes& data);

std::uint64_t SectionSize(std::uint64_t size, int block_bits, int data_bits);

Bytes Number(std::uint64_t value, int byte_count);
Bytes RawHeader(const std::string& name, std::uint64_t size);
Bytes ParamsSection(int block_bits, int data_bits);

struct Item {
  std::string name;
  Bytes data;
};

Bytes BuildArchive(int block_bits, int data_bits, const std::vector<Item>& items);
bool ParseArchive(const Bytes& archive, int& block_bits, int& data_bits,
                  std::vector<Item>& items);

void Append(Bytes& target, const Bytes& tail);
Bytes FromString(const std::string& text);
std::string ToString(const Bytes& bytes);

}  // namespace ref
