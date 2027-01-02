cmake_minimum_required(VERSION 3.21)
project(itch LANGUAGES C)

enable_testing()
find_package(Python3 3.12 REQUIRED COMPONENTS Interpreter)

set(CMAKE_C_STANDARD 17) # use C17
set(CMAKE_C_STANDARD_REQUIRED ON) # if C17 can't be used, stop and don't fall back silently
set(CMAKE_C_EXTENSIONS OFF) # strict ISO C17, no GNU extensions.

add_compile_options(
	-Wall -Wextra -Wpedantic
	-Wconversion -Wsign-conversion
	-Wshadow
	-Werror
)

if (CMAKE_C_COMPILER_ID STREQUAL "GNU")
	add_compile_options(-Wcast-align=strict)
else()
	add_compile_options(-Wcast-align)
endif()

add_library(
	itch
	STATIC
	src/book.c src/framer.c src/hist.c src/pool.c 
	src/rtx.c src/sub.c src/decode.c src/hash.c
	src/mold.c src/pub.c src/source.c src/msg.c
)

target_include_directories(
	itch
	PUBLIC
	include
)

target_compile_definitions(
	itch 
	PUBLIC 
	_DEFAULT_SOURCE
)

target_compile_features(
	itch 
	PUBLIC 
	c_std_17
)

add_executable(
	itch_stats
	apps/itch_stats.c
)

target_link_libraries(
	itch_stats
	PRIVATE
	itch
)

add_executable(
	itch_book
	apps/itch_book.c
)

target_link_libraries(
	itch_book
	PRIVATE
	itch
)

add_executable(
	itch_cut
	apps/itch_cut.c
)

target_link_libraries(
	itch_cut
	PRIVATE
	itch
)

add_executable(
	itch_dump
	apps/itch_dump.c
)

target_link_libraries(
	itch_dump
	PRIVATE
	itch
)

set(REF_COMPARE ${CMAKE_SOURCE_DIR}/tests/ref/compare.sh)
set(DUMP_COMPARE ${CMAKE_SOURCE_DIR}/tests/ref/compare_dump.sh)

add_test(NAME itch_cut_synthetic
	COMMAND ${CMAKE_SOURCE_DIR}/tests/itch_cut/run_tests.sh $<TARGET_FILE:itch_cut>)

set(PSX_DATA ${CMAKE_SOURCE_DIR}/data/20191230.PSX_ITCH_50)

if (EXISTS ${PSX_DATA})
	add_test(NAME itch_cut_realdata 
		COMMAND ${CMAKE_SOURCE_DIR}/tests/itch_cut/run_tests.sh $<TARGET_FILE:itch_cut> 
		${PSX_DATA} ${CMAKE_SOURCE_DIR}/tests/fixture/psx200k.bin 200000)
	set_tests_properties(itch_cut_realdata PROPERTIES LABELS "data" TIMEOUT 300)

	add_test(NAME ref_compare_psx_day
		COMMAND bash ${REF_COMPARE} $<TARGET_FILE:itch_stats> ${Python3_EXECUTABLE}
			${CMAKE_SOURCE_DIR}/ref/decode.py 
			${PSX_DATA})
	set_tests_properties(ref_compare_psx_day PROPERTIES LABELS "data;ref" TIMEOUT 600)

	add_test(NAME dump_compare_psx_day
		COMMAND bash ${DUMP_COMPARE} $<TARGET_FILE:itch_dump> ${Python3_EXECUTABLE}
		${CMAKE_SOURCE_DIR}/ref/decode.py ${PSX_DATA}
	)
	set_tests_properties(dump_compare_psx_day PROPERTIES LABELS "data;ref" TIMEOUT 1200)
endif()


add_executable(
	itch_pipe
	apps/itch_pipe.c
)

target_link_libraries(
	itch_pipe
	PRIVATE
	itch
)

add_executable(
	itch_pub
	apps/itch_pub.c
)

target_link_libraries(
	itch_pub
	PRIVATE
	itch
)

add_executable(
	itch_sub
	apps/itch_sub.c
)

target_link_libraries(
	itch_sub
	PRIVATE
	itch
)

add_executable(
	test_byteorder tests/unit/test_byteorder.c
)

target_link_libraries(
	test_byteorder
	PRIVATE
	itch
)

add_test(
	NAME byteorder
	COMMAND test_byteorder
)

add_executable(
	test_msg
	tests/unit/test_msg.c
)

target_link_libraries(
	test_msg
	PRIVATE
	itch
)

add_test(NAME itch_msg_len
	COMMAND test_msg
)

add_executable(
	test_framer
	tests/unit/test_framer.c
)

target_link_libraries(
	test_framer
	PRIVATE
	itch
)

add_test(
	NAME framer
	COMMAND test_framer
)

add_executable(
	test_decode
	tests/unit/test_decode.c
)

target_link_libraries(
	test_decode
	PRIVATE
	itch
)

add_test(
	NAME decoder
	COMMAND test_decode
)

add_executable(
	test_dispatch
	tests/unit/test_dispatch.c
)

target_link_libraries(
	test_dispatch
	PRIVATE
	itch
)

add_test(
	NAME dispatch
	COMMAND test_dispatch
)

add_executable(
	test_source
	tests/unit/test_source.c
)

target_link_libraries(
	test_source
	PRIVATE
	itch
)

add_test(
	NAME source
	COMMAND test_source ${CMAKE_SOURCE_DIR}/tests/fixture/psx200k.bin
)

add_executable(
	test_reader 
	tests/unit/test_reader.c)

target_link_libraries(
	test_reader 
	PRIVATE 
	itch)

add_test(NAME reader
         COMMAND test_reader ${CMAKE_SOURCE_DIR}/tests/fixture/psx200k.bin)
set_tests_properties(reader PROPERTIES TIMEOUT 60)

add_test(
	NAME ref_compare_fixture
	COMMAND bash ${REF_COMPARE} $<TARGET_FILE:itch_stats> ${Python3_EXECUTABLE} 
		${CMAKE_SOURCE_DIR}/ref/decode.py 
		${CMAKE_SOURCE_DIR}/tests/fixture/psx200k.bin
)
set_tests_properties(ref_compare_fixture PROPERTIES LABELS "ref" TIMEOUT 180)

add_test(
	NAME ref_compare_detects_difference
	COMMAND bash ${REF_COMPARE} $<TARGET_FILE:itch_stats> ${Python3_EXECUTABLE}
                 ${CMAKE_SOURCE_DIR}/tests/ref/wrong_ref.py
                 ${CMAKE_SOURCE_DIR}/tests/fixture/psx200k.bin
)
set_tests_properties(ref_compare_detects_difference PROPERTIES LABELS "ref" PASS_REGULAR_EXPRESSION "MISMATCH: report differs" TIMEOUT 180
)

add_test(NAME dump_compare_fixture
         COMMAND bash ${DUMP_COMPARE}
                 $<TARGET_FILE:itch_dump> ${Python3_EXECUTABLE}
                 ${CMAKE_SOURCE_DIR}/ref/decode.py
                 ${CMAKE_SOURCE_DIR}/tests/fixture/psx200k.bin)
set_tests_properties(dump_compare_fixture PROPERTIES LABELS "ref" TIMEOUT 180)

add_test(NAME dump_compare_detects_difference
         COMMAND bash ${DUMP_COMPARE}
                 $<TARGET_FILE:itch_dump> ${Python3_EXECUTABLE}
                 ${CMAKE_SOURCE_DIR}/tests/ref/wrong_ref.py
                 ${CMAKE_SOURCE_DIR}/tests/fixture/psx200k.bin)
set_tests_properties(dump_compare_detects_difference PROPERTIES
	LABELS "ref" PASS_REGULAR_EXPRESSION "MISMATCH: dump differs" TIMEOUT 180)

