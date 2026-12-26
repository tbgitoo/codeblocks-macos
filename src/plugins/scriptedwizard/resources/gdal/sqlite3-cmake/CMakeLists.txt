cmake_minimum_required(VERSION 3.16)
project(sqlite3_amalgamation C)

if(NOT SQLITE3_AMALGAMATION_DIR)
  message(FATAL_ERROR "Set -DSQLITE3_AMALGAMATION_DIR to the official amalgamation directory (sqlite3.c, sqlite3.h, shell.c).")
endif()

# Windows -D values may use backslashes; unescaped sequences like \U break CMake parsing.
file(TO_CMAKE_PATH "${SQLITE3_AMALGAMATION_DIR}" SQLITE3_AMALGAMATION_DIR)

if(NOT EXISTS "${SQLITE3_AMALGAMATION_DIR}/sqlite3.c")
  message(FATAL_ERROR "sqlite3.c was not found in SQLITE3_AMALGAMATION_DIR=${SQLITE3_AMALGAMATION_DIR}")
endif()
if(NOT EXISTS "${SQLITE3_AMALGAMATION_DIR}/sqlite3.h")
  message(FATAL_ERROR "sqlite3.h was not found in SQLITE3_AMALGAMATION_DIR")
endif()
if(NOT EXISTS "${SQLITE3_AMALGAMATION_DIR}/shell.c")
  message(FATAL_ERROR "shell.c was not found in SQLITE3_AMALGAMATION_DIR")
endif()

add_library(sqlite3 SHARED "${SQLITE3_AMALGAMATION_DIR}/sqlite3.c")
set_target_properties(sqlite3 PROPERTIES PREFIX "" OUTPUT_NAME sqlite3)
target_include_directories(sqlite3 PUBLIC "${SQLITE3_AMALGAMATION_DIR}")

target_compile_definitions(sqlite3 PRIVATE
  SQLITE_ENABLE_RTREE=1
  SQLITE_ENABLE_COLUMN_METADATA=1
  SQLITE_THREADSAFE=1
)

if(WIN32)
  target_compile_definitions(sqlite3 PRIVATE "SQLITE_API=__declspec(dllexport)")
endif()

add_executable(sqlite3_cli "${SQLITE3_AMALGAMATION_DIR}/shell.c")
target_link_libraries(sqlite3_cli PRIVATE sqlite3)
set_target_properties(sqlite3_cli PROPERTIES OUTPUT_NAME sqlite3)

install(TARGETS sqlite3 sqlite3_cli
  RUNTIME DESTINATION bin
  ARCHIVE DESTINATION lib
  LIBRARY DESTINATION lib
)

install(FILES "${SQLITE3_AMALGAMATION_DIR}/sqlite3.h" DESTINATION include)