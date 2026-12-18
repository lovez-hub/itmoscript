# ITMOScript

Интерпретатор разбирает программу в дерево выражений и выполняет её. Поддерживает функции, циклы, списки, срезы и вложенные области видимости.

Учебная работа ИТМО по C++.

## Сборка и запуск

Нужен компилятор с поддержкой C++20. Запустите команды из корня проекта.

```sh
mkdir -p build
c++ -std=c++20 -I. -Ilib bin/main.cpp lib/interpreter.cpp -o build/itmoscript
printf 'print([2, 3, 5][1] * 14)\n' > build/answer.is
./build/itmoscript build/answer.is
```

Пример выводит `42`. Без пути к файлу интерпретатор читает программу из стандартного ввода до конца потока.

## Тесты

В каталоге `tests` 44 теста на операции, списки, строки, области видимости и стандартную библиотеку. Чтобы запустить их, установите GoogleTest с конфигурацией для CMake.

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
```
