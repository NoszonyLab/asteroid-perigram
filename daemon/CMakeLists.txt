cmake_minimum_required(VERSION 3.16)
project(perigramd VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

include(GNUInstallDirs)
find_package(Qt6 REQUIRED COMPONENTS Core DBus)

option(PERIGRAM_DAEMON "Build the daemon, which needs TDLib" ON)
option(PERIGRAM_TESTS "Build the tests" OFF)

add_library(model STATIC model.cpp)
target_include_directories(model PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(model PUBLIC Qt6::Core)

if(PERIGRAM_DAEMON)
	find_library(TDJSON tdjson REQUIRED)
	find_path(TDJSON_INCLUDE td/telegram/td_json_client.h REQUIRED)
	find_library(QRENCODE qrencode REQUIRED)
	find_path(QRENCODE_INCLUDE qrencode.h REQUIRED)
	if(NOT PERIGRAM_API_HEADER)
		message(FATAL_ERROR "PERIGRAM_API_HEADER is not set, see README.md")
	endif()
	add_executable(perigramd main.cpp service.cpp tdtelegram.cpp telegram.h)
	target_include_directories(perigramd PRIVATE ${TDJSON_INCLUDE} ${QRENCODE_INCLUDE})
	target_compile_definitions(perigramd PRIVATE
		PERIGRAM_API_HEADER="${PERIGRAM_API_HEADER}"
		PERIGRAM_VERSION="${PROJECT_VERSION}")
	target_link_libraries(perigramd PRIVATE model Qt6::DBus ${TDJSON} ${QRENCODE})
	install(TARGETS perigramd DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()

if(PERIGRAM_TESTS)
	find_package(Qt6 REQUIRED COMPONENTS Test)
	enable_testing()
	add_executable(model-test tests/model_test.cpp)
	target_link_libraries(model-test PRIVATE model Qt6::Test)
	add_test(NAME model COMMAND model-test)
	add_executable(service-test tests/service_test.cpp service.cpp telegram.h)
	# Stands in for the headers of qrencode and of the API id.
	target_include_directories(service-test BEFORE PRIVATE tests/stubs)
	target_compile_definitions(service-test PRIVATE PERIGRAM_API_HEADER="api.h" PERIGRAM_VERSION="test")
	target_link_libraries(service-test PRIVATE model Qt6::DBus Qt6::Test)
	add_test(NAME service COMMAND service-test)
endif()
