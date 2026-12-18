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
        '-I', file_dir(),
        '-I', file_dir() + '/hla_dnb/include',
        '-I', file_dir() + '/board_vision/include',
        '-I', file_dir() + '/build',
        '-I', file_dir() + '/build/test/_deps/doctest-src',
        '-I', file_dir() + '/build/_deps/nlohmann_json-src/include',
        '-I', file_dir() + '/build/_deps/opencv-src/include/',
        '-I', file_dir() + '/build/_deps/doctest-src/',
        '-I', file_dir() + '/build/_deps/pybind11-src/include',
        '-I', file_dir() + '/build/_deps/onnxruntime-src/include/',
        '-I', file_dir() + '/build/_deps/opencv-src/modules/core/include/',
        '-I', file_dir() + '/build/_deps/opencv-src/modules/calib3d/include/',
        '-I', file_dir() + '/build/_deps/cli11-src/include',
        ]

def Settings ( filename, **kwargs ):
    return { 'flags': flags
            , 'do_cache': True
            }
