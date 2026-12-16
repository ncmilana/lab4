# Тесты

Набор тестов для поиска внесённого бага лежит в `harness/`. Три команды (WSL /
Ubuntu, нужен `cmake` 3.22+ и `g++` с C++23):

```bash
cd harness
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
ctest --test-dir build --output-on-failure --stop-on-failure
```

Прогон занимает несколько секунд. Упавший тест называет сломанную функцию и
печатает строку «ищи баг здесь» с файлом лабы.

Подробности — что означает каждый слой, таблица «упал такой-то тест → сломана
такая-то функция», описание формата архива и мутационная проверка — в
[`harness/README.md`](harness/README.md).
