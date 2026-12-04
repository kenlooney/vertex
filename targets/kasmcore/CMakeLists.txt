file(GLOB_RECURSE KASMCORE_SOURCES CONFIGURE_DEPENDS "src/*.c" "src/*.cpp" "include/*.h")
add_library(kasmcore STATIC ${KASMCORE_SOURCES})
target_include_directories(kasmcore PUBLIC "include")
target_link_libraries(kasmcore PUBLIC vertex utils)