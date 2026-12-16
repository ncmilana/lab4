cmake_minimum_required(VERSION 3.22)

project(hamarc_harness LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Путь к лабе. По умолчанию — каталог на уровень выше: harness/ лежит внутри
# репозитория. Корневой CMakeLists.txt репозитория намеренно не подключается,
# иначе вместе с ним подтянулись бы tests/ самой лабы.
set(HAMARC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/.."
    CACHE PATH "Path to the labwork4 repository")
get_filename_component(HAMARC_DIR_ABS "${HAMARC_DIR}" ABSOLUTE
                       BASE_DIR "${CMAKE_SOURCE_DIR}")
if(NOT EXISTS "${HAMARC_DIR_ABS}/lib/CMakeLists.txt")
  message(FATAL_ERROR "No lib/CMakeLists.txt under HAMARC_DIR=${HAMARC_DIR_ABS}")
endif()

set(HAMARC_LIB_DIR "${HAMARC_DIR_ABS}/lib")

# Проверка границ в operator[] у vector и string. Нужна потому, что типичный
# баг «цикл до block_bits включительно» пишет мимо конца буфера: без этого он
# остаётся тихим неопределённым поведением и тесты его не видят, а с этим
# программа честно падает на том самом тесте. Стоит одно сравнение на обращение
# и действует на все цели ниже, включая файлы лабы.
add_compile_definitions(_GLIBCXX_ASSERTIONS)
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_definitions(_LIBCPP_ENABLE_ASSERTIONS=1)
endif()

add_subdirectory("${HAMARC_LIB_DIR}" hamarc_lib_build)
add_subdirectory("${HAMARC_DIR_ABS}/bin" hamarc_bin_build)

include(FetchContent)
FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/releases/download/v1.16.0/googletest-1.16.0.tar.gz
  DOWNLOAD_EXTRACT_TIMESTAMP ON
  FIND_PACKAGE_ARGS NAMES GTest
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

set(HARNESS_COMMON src/test_main.cpp src/reference.cpp src/support.cpp)

# Слой 0: тесты внутренних функций. Файл лабы подключается в тестовую единицу
# трансляции директивой #include, поэтому видны и те функции, которых нет в
# заголовках. Каждая такая программа — отдельная: два подключённых файла в
# одной единице трансляции столкнулись бы одноимёнными помощниками. Библиотека
# hamarc_lib сюда не линкуется (были бы дублирующиеся символы) — нужные файлы
# лабы собираются отдельными единицами трансляции.
function(add_probe name probe_source)
  add_executable(${name} src/${probe_source} ${HARNESS_COMMON} ${ARGN})
  target_include_directories(${name} PRIVATE src "${HAMARC_LIB_DIR}")
  target_link_libraries(${name} PRIVATE GTest::gtest)
endfunction()

add_probe(probe_hamming p_hamming.cpp)
add_probe(probe_storage p_storage.cpp "${HAMARC_LIB_DIR}/hamming.cpp")
add_probe(probe_parser p_parser.cpp "${HAMARC_LIB_DIR}/hamming.cpp")
add_probe(probe_core p_core_logic.cpp "${HAMARC_LIB_DIR}/storage.cpp"
          "${HAMARC_LIB_DIR}/hamming.cpp")

# Слои 1-4: сборка из проверенных кирпичей, через публичные заголовки лабы.
add_executable(
  hamarc_unit
  ${HARNESS_COMMON}
  src/l1_hamming_test.cpp
  src/l2_storage_test.cpp
  src/l3_parser_test.cpp
  src/l4_operations_test.cpp
)
target_include_directories(hamarc_unit PRIVATE src)
target_link_libraries(hamarc_unit PRIVATE GTest::gtest hamarc_lib)

# Слой 5: запуск собранного бинарника.
add_executable(hamarc_cli ${HARNESS_COMMON} src/l5_cli_test.cpp)
target_include_directories(hamarc_cli PRIVATE src)
target_link_libraries(hamarc_cli PRIVATE GTest::gtest)
target_compile_definitions(hamarc_cli PRIVATE HAMARC_EXE="$<TARGET_FILE:hamarc>")
add_dependencies(hamarc_cli hamarc)

enable_testing()
include(GoogleTest)
# PRE_TEST: список тестов собирается в момент ctest, а не на сборке — иначе
# сборка с санитайзерами падала бы прямо в cmake. Порядок вызовов задаёт
# порядок тестов в ctest: сначала отдельные функции (слой L0), потом сборка из
# них. С --stop-on-failure это и есть «остановиться на самом нижнем сломанном
# уровне».
gtest_discover_tests(probe_hamming DISCOVERY_MODE PRE_TEST
                     PROPERTIES TIMEOUT 900 LABELS "L0;hamming")
gtest_discover_tests(probe_storage DISCOVERY_MODE PRE_TEST
                     PROPERTIES TIMEOUT 900 LABELS "L0;storage")
gtest_discover_tests(probe_parser DISCOVERY_MODE PRE_TEST
                     PROPERTIES TIMEOUT 900 LABELS "L0;parser")
gtest_discover_tests(probe_core DISCOVERY_MODE PRE_TEST
                     PROPERTIES TIMEOUT 900 LABELS "L0;core")
gtest_discover_tests(hamarc_unit DISCOVERY_MODE PRE_TEST
                     PROPERTIES TIMEOUT 900 LABELS "unit")
gtest_discover_tests(hamarc_cli DISCOVERY_MODE PRE_TEST
                     PROPERTIES TIMEOUT 900 LABELS "cli")
