import os
import ycm_core

def file_dir():
    return os.path.dirname(os.path.abspath(__file__))

flags = [
        # '-Wall',
        '-O3',
        '-std=c++20',
        '-xc++',
        '-DNDEBUG',
        '-Wall',
        '-Wextra',
        '-Werror',
        '-Wno-long-long',
        '-Wno-variadic-macros',
        '-fexceptions',
        '-ferror-limit=10000' ,
        '-I', '/usr/include/x86_64-linux-gnu/qt6',
        '-I', file_dir() + '/dots_and_boxes/include',
        '-I', file_dir() + '/dots_and_boxes/source',
        '-I', file_dir() + '/build/test/_deps/doctest-src',
        '-I', file_dir() + '/build/dots_and_boxes/_deps/nlohmann_json-src/include',
        '-I', file_dir() + '/build/qt_standalone1/_deps/nlohmann_json-src/include'
        ]

def Settings ( filename, **kwargs ):
    return { 'flags': flags
            , 'do_cache': True
            }
