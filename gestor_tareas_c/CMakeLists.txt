cmake_minimum_required(VERSION 3.20)
project(Enfoque VERSION 1.0.0 LANGUAGES C)

add_executable(Enfoque WIN32 main.c)
target_compile_features(Enfoque PRIVATE c_std_11)
target_compile_options(Enfoque PRIVATE -Wall -Wextra)
target_link_libraries(Enfoque PRIVATE comctl32 gdi32)
