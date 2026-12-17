# Набор тестов для лабы 4 (HamArc)

Набор устроен так, чтобы при защите, когда преподаватель меняет **одну строку**
в `lib/` или `bin/`, упал тест, в сообщении которого **названа сломанная
функция**. Не «два байта не совпали», а «функция `SolveParityBit(block_bits=72,
..., parity_pos=8)` посчитала чётность не по тем позициям».

Набор лежит целиком в `harness/`. Ни один файл лабы он не меняет и не трогает:
`lib/`, `bin/`, `tests/`, корневой `CMakeLists.txt` остались как были.

---

## Как запускать (WSL / Ubuntu)

Нужны `cmake` (3.22+), `g++` с поддержкой C++23, `python3` (только для
мутационного скрипта) и интернет на первую сборку — GoogleTest качается через
`FetchContent`.

```bash
sudo apt install -y cmake g++ make   # если ещё не стоят
cd harness
cmake --preset default      # сконфигурировать (качает GoogleTest)
cmake --build --preset default   # собрать
ctest --preset default      # прогнать всё, остановиться на первом падении
```

Если `--preset` в вашей версии CMake капризничает, то же самое руками:

```bash
cd harness
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
ctest --test-dir build --output-on-failure --stop-on-failure
```

Весь прогон занимает несколько секунд.

### Полезные варианты

```bash
ctest --preset L0                 # только тесты отдельных функций
ctest --preset all                # не останавливаться, показать все падения
ctest --test-dir build -R L0Hamming --output-on-failure   # фильтр по имени
ctest --test-dir build -L storage --output-on-failure      # фильтр по метке
./build/probe_hamming --gtest_filter='L0Hamming_FixBlock*'  # одна программа напрямую
```

Метки: `L0`, `hamming`, `storage`, `parser`, `core`, `unit`, `cli`.

### Санитайзеры (необязательно)

```bash
cmake --preset san && cmake --build --preset san && ctest --preset san
```

Это отдельный пресет и отдельный каталог сборки `build-san`. В обязательный
путь он не входит: нужен, только если подозрение на выход за границы буфера.

---

## Что означает каждый слой

Тесты идут снизу вверх; `ctest` выполняет их в этом порядке, а
`--stop-on-failure` останавливает на самом нижнем сломанном уровне. Чем ниже
упало, тем точнее указана причина.

| Слой | Программа | Что проверяет | Файл лабы |
|---|---|---|---|
| `L0Hamming_*` | `probe_hamming` | каждая функция кодека по отдельности | `lib/hamming.cpp` |
| `L0Storage.*` | `probe_storage` | каждая функция формата по отдельности | `lib/storage.cpp` |
| `L0Parser.*` | `probe_parser` | каждая функция разбора аргументов | `lib/parser.cpp` |
| `L0Core.*` | `probe_core` | каждая операция архиватора по отдельности | `lib/core_logic.cpp` |
| `L1Hamming.*` | `hamarc_unit` | кодек целиком: свойства кода Хэмминга | `lib/hamming.cpp` |
| `L2Storage.*` | `hamarc_unit` | формат архива на диске, границы секций | `lib/storage.cpp` |
| `L3Parser.*` | `hamarc_unit` | командная строка целиком | `lib/parser.cpp` |
| `L4Operations.*` | `hamarc_unit` | `core_logic::Run` для всех шести команд | `lib/core_logic.cpp` |
| `L5Cli.*` | `hamarc_cli` | запуск бинарника: коды возврата и вывод | `bin/main.cpp` |

Всего 121 тест: 89 на слое L0 (29 кодек, 25 формат, 14 аргументы, 21
операции), 26 на слоях L1–L4 и 6 на L5. Полный прогон — около 4 секунд.

### Четыре приёма, на которых всё держится

1. **Подключение файла лабы целиком.** Большая часть функций лабы не объявлена
   в заголовках (`CountParityBits`, `PlaceBits`, `SolveParityBit`, `ReadChunk`,
   `ParseCommand`, `AddFile`, `CopyFiles`, …). Поэтому тестовая единица
   трансляции делает `#include "hamming.cpp"` и обращается к ним напрямую. Из-за
   этого на каждый `.cpp` лабы заведена **отдельная программа** `probe_*`: два
   подключённых файла в одной единице трансляции столкнулись бы одинаковыми
   именами, а линковка `hamarc_lib` дала бы дублирующиеся символы.

2. **Независимый эталон** (`src/reference.{h,cpp}`). Проверка «закодировали —
   раскодировали — совпало» бесполезна против парного бага в кодере и декодере:
   он сам себя гасит. Поэтому в `src/reference.cpp` лежит своя реализация кода
   Хэмминга и формата архива, написанная другой структурой (длина блока
   подбирается перебором позиций, а не формулой; чётность считается подсчётом
   единиц, а не XOR), и тесты сравнивают **байты** архива лабы с байтами
   эталона.

3. **Подсказка «ищи баг здесь».** Вместо `gtest_main` у всех программ свой
   `main` (`src/test_main.cpp`) со слушателем, который на каждый упавший тест
   печатает файл лабы по префиксу имени набора. Под `ctest` каждый тест — это
   отдельный процесс, и подсказку больше неоткуда взять.

4. **Проверка границ в `operator[]`.** Сборка идёт с `_GLIBCXX_ASSERTIONS`
   (и `_LIBCPP_ENABLE_ASSERTIONS` под clang), поэтому обращение за конец
   `std::vector` не остаётся тихим неопределённым поведением, а роняет
   процесс. Типичная правка «цикл до `block_bits` включительно» без этого
   проходила бы мимо тестов: лишний байт пишется за конец буфера и на
   результат не влияет. С проверкой падает тест той самой функции — например,
   `L0Hamming_PlaceBits.PutsDataIntoNonParityPositions`. Стоит это одно
   сравнение на обращение; на скорость прогона не влияет.

---

## Упал такой-то тест → сломана такая-то функция

Сообщение теста всегда называет функцию само. Таблица — чтобы искать от имени
теста.

### `lib/hamming.cpp`

| Тест | Где искать |
|---|---|
| `L0Hamming_CountParityBits.*` | `CountParityBits` — условие цикла `(1 << parity_bits) < data_bits + parity_bits + 1` |
| `L0Hamming_IsValidBlock.*` | `IsValidBlock` — формула `data_bits + CountParityBits(data_bits) + 1`, проверка `data_bits <= 0` |
| `L0Hamming_IsParityPosition.*` | `IsParityPosition` — `(pos & (pos - 1)) == 0` |
| `L0Hamming_PlaceBits.*` | `PlaceBits` — границы цикла, `data_index` |
| `L0Hamming_SolveParityBit.*` | `SolveParityBit` — маска `(parity_pos & pos) != 0`, начало цикла с 1 |
| `L0Hamming_SolveAllParity.*` | `SolveAllParity` — цикл по 1..block_bits-1 (нулевая позиция не в счёт) |
| `L0Hamming_EncodeBlock.*` | `EncodeBlock` — порядок: разложить, посчитать паритеты, записать `block[0]` |
| `L0Hamming_SolveSyndrome.*` | `SolveSyndrome` — `syndrome += pos` только для контрольных позиций |
| `L0Hamming_FixBlock.*` | `FixBlock` — условия `syndrome == 0`, `block[0] != all_parity`, `syndrome < block_bits` |
| `L0Hamming_ExtractBits.*` | `ExtractBits` — пропуск контрольных позиций |
| `L0Hamming_BytesToBits.*` | `BytesToBits` — порядок бит в байте (старший первым) |
| `L0Hamming_BitsToBytes.*` | `BitsToBytes` — сборка байта `byte * 2 + bit`, шаг цикла 8 |
| `L0Hamming_CutBits.*` | `CutBits` — границы `start`, `start + count` |
| `L0Hamming_AppendBits.*` | `AppendBits` |
| `L0Hamming_EncodeChunk.*` | `EncodeChunk` — 8 частей, смещение `part * data_bits` |
| `L0Hamming_DecodeChunk.*` | `DecodeChunk` — 8 частей, смещение `part * block_bits` |
| `L1Hamming.*` | кодек целиком: если L0 зелёный, а L1 нет — смотри `EncodeChunk`/`DecodeChunk` и `IsValidBlock` |

### `lib/storage.cpp`

| Тест | Где искать |
|---|---|
| `L0Storage.Constants` | `kParamsBlockBits`, `kParamsDataBits`, `kMetaSize` |
| `L0Storage.AppendNumber` | `AppendNumber` — порядок байт (big-endian), сдвиг `8 * i` |
| `L0Storage.ReadNumber` | `ReadNumber` — `value * 256 + byte`, продвижение `position` |
| `L0Storage.EncodedSize` | `EncodedSize` — `ceil(size / data_bits) * block_bits` |
| `L0Storage.WriteBytes` / `.ReadBytes` | `WriteBytes`, `ReadBytes` — очистка вектора, возврат `false` на конце файла |
| `L0Storage.WriteChunk` / `.ReadChunk` | `WriteChunk` (добивка нулями), `ReadChunk` (обрезка хвоста, учёт остатка) |
| `L0Storage.WriteSection` / `.ReadSection` | `WriteSection`, `ReadSection` — нарезка на куски, `resize(size)` |
| `L0Storage.ReadSectionRefusesDoubleError` | `ReadSection` — ветка `if (!DecodeChunk(...)) return false` |
| `L0Storage.StringToBytes` / `.BytesToString` | одноимённые функции |
| `L0Storage.WriteParams` / `.ReadParams*` | `WriteParams`, `ReadParams` — 2+2 байта и проверка `IsValidBlock` |
| `L0Storage.WriteFileHeader` / `.ReadFileHeader` | заголовок: 2 байта длины имени, 8 байт размера, затем секция имени |
| `L0Storage.ReadFileHeaderRefusesCutName` | `ReadFileHeader` — вторая ветка `if (!ReadSection(...)) return false`, та, что читает имя |
| `L0Storage.WriteFileData` / `.ReadFileData` | `WriteFileData`, `ReadFileData` |
| `L0Storage.SkipFileData` | `SkipFileData` — `seekg` на `EncodedSize` |
| `L0Storage.CopyFileData` | `CopyFileData` — перекодировка в другие параметры |
| `L0Storage.CopyFileDataRefusesBrokenSource` | `CopyFileData` — ветка `if (!ReadChunk(...)) return false` |
| `L2Storage.*` | связка функций формата: границы между секциями, поведение на порче |

### `lib/parser.cpp`

| Тест | Где искать |
|---|---|
| `L0Parser.Defaults` | значения полей `Options` в `parser.h` (72 и 64) |
| `L0Parser.ParseCommand*` | `ParseCommand` — таблица ключей |
| `L0Parser.ParseNumber` | `ParseNumber` — `text.size() > 9`, `isdigit`, `result * 10 + ...` |
| `L0Parser.TakeValue` | `TakeValue` — сравнение префикса, вырезание значения |
| `L0Parser.ParseArgument*` | `ParseArgument` — `-f`/`--file`, `--block=`, `--data=`, `++index`, `arg[0] == '-'` |
| `L0Parser.CountCommands` | `CountCommands` |
| `L0Parser.ParseArgs*` | `ParseArgs` — `== 1`, непустое имя архива, `IsValidBlock` |
| `L3Parser.*` | разбор целиком |

### `lib/core_logic.cpp`

| Тест | Где искать |
|---|---|
| `L0Core.IsInList` | `IsInList` |
| `L0Core.ShouldExtract` | `ShouldExtract` — `file_names.empty() \|\| IsInList(...)` |
| `L0Core.AddFile*` | `AddFile` — `filename()`, `file_size`, порядок заголовка и данных |
| `L0Core.Create*` | `Create` — `WriteParams` + цикл `AddFile` |
| `L0Core.ExtractFile` | `ExtractFile` |
| `L0Core.Extract*` | `Extract` — цикл `while (in.peek() != EOF)`, выбор `ExtractFile`/`SkipFileData` |
| `L0Core.List` | `List` — порядок имён, `SkipFileData` |
| `L0Core.ListRefusesBadArchive` | `List` — ветки `if (!ReadParams(...))` и `if (!ReadFileHeader(...))` |
| `L0Core.Append` | `Append` — параметры берутся из архива, открытие на `app` |
| `L0Core.CopyFiles` | `CopyFiles` — пропуск по списку, `continue` |
| `L0Core.Delete` | `Delete` — временный файл и `rename` |
| `L0Core.DeleteRefusesBrokenArchive` | `Delete` — ветка `if (!CopyFiles(...)) return false`: архив нельзя подменять результатом неудавшегося копирования |
| `L0Core.AppendArchive` | `AppendArchive` — секция параметров чужого архива не переносится |
| `L0Core.Concatenate` | `Concatenate` |
| `L0Core.Run*` | `Run` — диспетчер команд |
| `L4Operations.*` | операции целиком |

### `bin/main.cpp`

| Тест | Где искать |
|---|---|
| `L5Cli.BadArgumentsAreRejected` | `main` — возврат 1 и текст `Invalid arguments` при неверных аргументах |
| `L5Cli.FailedOperationIsReported` | `main` — возврат 1 и текст `Operation failed`, когда `Run` вернула false |
| остальные `L5Cli.*` | если упал только L5, а слои ниже зелёные, смотри `main.cpp`; иначе сначала чини нижний слой |

---

## Формат архива, как его пишет эта лаба

Пригодится, если придётся читать архив глазами (`xxd archive.haf | head`).

```
[секция параметров]              кодируется парой (8, 4), занимает 8 байт
   2 байта block_bits, big-endian
   2 байта data_bits,  big-endian
на каждый файл три секции подряд, кодируются парой (block_bits, data_bits):
[секция заголовка]  10 байт: 2 байта длины имени + 8 байт размера файла
[секция имени]      байты имени
[секция данных]     содержимое файла
```

* **секция** — это данные, нарезанные на куски по `data_bits` **байт**; хвост
  добивается нулями до полного куска; каждый кусок превращается в `block_bits`
  байт;
* **кусок** — это 8 блоков Хэмминга: его `8 * data_bits` бит режутся на 8 групп
  по `data_bits` бит, каждая кодируется в блок из `block_bits` бит (нулевая
  позиция — общая чётность, степени двойки — паритеты Хэмминга, остальные —
  данные), биты блоков склеиваются и собираются обратно в байты, старший бит
  первым;
* пара параметров согласована, когда `block_bits == data_bits +
  CountParityBits(data_bits) + 1`. По умолчанию (72, 64); другие рабочие пары:
  (4, 1), (6, 2), (7, 3), (8, 4), (10, 5), (11, 6), (12, 7), (13, 8), (16, 11),
  (32, 26), (39, 32), (64, 57).

---

## Мутационная проверка (необязательная, для самопроверки набора)

Это инструмент для проверки **самих тестов**, а не лабы. Перед защитой он не
нужен: достаточно `ctest`.

`scripts/mutants.py` копирует `lib/` и `bin/` во временную папку, вносит по
одной правке в строку (сравнение на противоположное, число +1, `^` на `|`,
сдвиг в другую сторону, `return true` ↔ `return false`, `++` на `--`),
пересобирает и прогоняет тесты. Выживший мутант — строка, баг в которой набор
не ловит. Репозиторий при этом не меняется.

```bash
cd harness
python3 scripts/mutants.py --budget 900            # всё
python3 scripts/mutants.py --files lib/hamming.cpp # один файл
python3 scripts/mutants.py --step 3                # каждая третья строка, быстро
```

### Режим `--deep`

По умолчанию на строку берётся **одна** правка — первая подошедшая. Ключ
`--deep` берёт все применимые: каждое сравнение, каждое число (и +1, и −1),
каждый `return`. Мутантов становится примерно в полтора раза больше, прогон —
около 4–5 минут:

```bash
python3 scripts/mutants.py --deep --budget 2400
```

### Выжившие мутанты

Последний прогон, `--deep`, на неизменённом коде: **344 мутанта, 338 убито,
1 по таймауту (зависание — тоже пойманный баг), 5 выжило.** Ни один не перестал
компилироваться.

До этого прогона выживших было 12. Шесть из них оказались настоящими дырами —
это ветки обработки ошибок, где правка `return false` → `return true` оставалась
незамеченной: функция читала мусор и отчитывалась об успехе. Под них написаны
тесты `L0Storage.ReadSectionRefusesDoubleError`,
`L0Storage.ReadFileHeaderRefusesCutName`,
`L0Storage.CopyFileDataRefusesBrokenSource`, `L0Core.ListRefusesBadArchive`,
`L0Core.DeleteRefusesBrokenArchive`, а в таблицу
`L0Hamming_CountParityBits.KnownTable` добавлена строка `data_bits = 0`.

Разбор оставшихся пяти — ни один не прячет настоящий баг, все пять
**эквивалентные**: наблюдаемое поведение программы не меняется вообще.

| Строка | Правка | Почему поведение не меняется |
|---|---|---|
| `hamming.cpp:29` | в `PlaceBits` `pos = 1` → `0` | нулевая позиция — степень двойки, `IsParityPosition(0)` возвращает `true`, и данные в неё всё равно не кладутся |
| `hamming.cpp:29` | в `PlaceBits` `pos = 1` → `2` | позиция 1 — тоже контрольная, цикл её и так пропускает |
| `hamming.cpp:125` | в `BitsToBytes` `uint8_t byte = 0` → `1` | за восемь итераций `byte * 2 + bit` единица превращается в 256, а это тот же ноль в `uint8_t` |
| `storage.cpp:63` | в `WriteChunk` `chunk.size() < data_bits` → `<=` | кусок добивается до `data_bits + 1` байт, но `EncodeChunk` читает ровно `8 * data_bits` бит и лишний байт не трогает |
| `storage.cpp:78` | в `ReadChunk` `count < data_size` → `<=` | при `count == data_bits` обе ветки дают одно и то же: `resize(data_bits)` ничего не меняет, остаток в обоих случаях обнуляется |

Для защиты это значит: если преподаватель сломает ровно одну из этих пяти строк,
программа продолжит работать правильно — чинить будет нечего.

### Проверка инъекцией

Отдельно от мутационного прогона в набор вносили по одному баги руками (во
временной копии лабы, сам репозиторий не трогался) и смотрели, какой тест упадёт
первым и что он напишет. Десять правок, по две-три на каждый файл лабы:

| Правка | Первый упавший тест |
|---|---|
| `hamming.cpp`: `(1 << parity_bits) < ...` → `<=` | `L0Hamming_CountParityBits.KnownTable` — «функция `CountParityBits(1)` вернула неверное число контрольных бит» |
| `hamming.cpp`: `(pos & (pos - 1))` → `(pos & (pos + 1))` | `L0Hamming_IsParityPosition.MatchesPowersOfTwo` — «функция `IsParityPosition(2)` вернула false, ожидалось true» |
| `hamming.cpp`: `for (int j = 7; j >= 0; j--)` → `for (int j = 0; j < 8; j++)` | `L0Hamming_BytesToBits.HighBitFirst` — «порядок должен быть от старшего бита к младшему» |
| `hamming.cpp`: `syndrome < block_bits` → `<=` | `L0Hamming_FixBlock.RefusesSyndromeOutsideBlock` — называет позиции трёх ошибок и синдром |
| `hamming.cpp`: в `PlaceBits` `pos < block_bits` → `<=` | `L0Hamming_PlaceBits.PutsDataIntoNonParityPositions` — падение на проверке границ `operator[]` |
| `hamming.cpp`: в `SolveParityBit` `pos < block_bits` → `<=` | `L0Hamming_SolveParityBit.IgnoresOverallParityBit` — то же |
| `storage.cpp`: `kMetaSize = 10` → `11` | `L0Storage.Constants` — «константа `kMetaSize` изменилась» |
| `storage.cpp`: `(size + (data_size - 1)) / data_size` → `(size + data_size) / data_size` | `L0Storage.EncodedSize` — «функция `EncodedSize(size=0, ...)` посчитала длину неверно» |
| `parser.cpp`: `text.size() > 9` → `> 8` | `L0Parser.ParseNumber` — «функция `ParseNumber("999999999")` отказалась разбирать число» |
| `core_logic.cpp`: `file_names.empty() \|\|` → `&&` | `L0Core.ShouldExtract` — «без явного списка распаковывается всё» |

---

## Известные особенности их кода

Это **не баги, которые надо чинить**, а места, где поведение лабы зафиксировано
тестами как есть. Знать о них полезно: если преподаватель сломает что-то рядом,
падение будет выглядеть именно здесь.

1. **`IsParityPosition(0)` возвращает `true`.** `(0 & -1) == 0`. На работу это
   не влияет: все циклы лабы начинаются с позиции 1, а нулевая позиция и правда
   отведена под общую чётность. Тест `L0Hamming_IsParityPosition` поэтому
   проверяет диапазон 1..1024 и нулевую позицию не трогает.

2. **`--extract` не сообщает о том, что запрошенного файла в архиве нет.** Если
   позвать `hamarc -x -f a.haf нет-такого.txt`, команда вернёт 0 и не создаст
   ничего. Тесты это поведение не считают ошибкой и не проверяют обратного.

3. **`--create` при неудаче оставляет недописанный архив.** Если один из файлов
   не открылся, `Create` возвращает `false`, но уже записанные байты остаются на
   диске. Тесты проверяют только код возврата.

4. **`ParseNumber` принимает ведущие нули** (`--block=0072` работает) и
   ограничен девятью знаками. Так в коде, так и зафиксировано.

5. **Пустой аргумент `""` считается именем файла**, а не ошибкой: `arg[0]` у
   пустой строки — нулевой символ, а не `'-'`.

6. **`--list` не замечает, что архив обрезан с конца.** Если у архива отрезать
   хвост, `hamarc -l -f архив` напечатает имена всех записей и вернёт 0:
   `SkipFileData` делает `seekg` за конец файла, а это в C++ не ошибка, и
   следующая же проверка `in.peek() != EOF` завершает цикл как при нормальном
   конце архива. `--extract` на том же архиве честно возвращает 1. Тест
   `L0Core.ListRefusesBadArchive` поэтому проверяет две другие ветки отказа —
   несогласованную пару параметров и неисправимую ошибку в заголовке записи, а
   обрезанный хвост не трогает.

7. **`--block`/`--data` действуют только на `--create` и `--concatenate`.** Для
   `--extract`, `--list`, `--append`, `--delete` параметры читаются из самого
   архива, а значения из командной строки игнорируются. Тесты
   `L4Operations.AppendKeepsArchiveParameters` и
   `L5Cli.ShortOptionsAndCustomParameters` на это и опираются.

---

## Не вливать в `main` до сдачи

Ветка `tests-harness` — рабочая. В `main` её вливать **не нужно**: в задании
лабы своего набора тестов нет, а лишние 3 тысячи строк в сданном репозитории
никому не помогут. Перед защитой достаточно собрать набор локально и держать
терминал открытым.

Если ветку случайно слили — `harness/` и `TESTS.md` можно просто удалить одним
коммитом, ничего в `lib/` и `bin/` от них не зависит.
