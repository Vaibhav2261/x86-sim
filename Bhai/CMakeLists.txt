cmake_minimum_required(VERSION 3.10)
project(
    bhai
    VERSION 1.0
    DESCRIPTION "Bhai Project"
    LANGUAGES CXX   
)

add_library(
    memory
    STATIC
    include/memory.cpp
)
target_include_directories(include)

add_library(
    
)