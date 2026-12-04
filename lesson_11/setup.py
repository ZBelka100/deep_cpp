from setuptools import Extension, setup

setup(
    name="cjson",
    version="0.1.0",
    description="JSON parser and serializer using the Python/C API",
    python_requires=">=3.10",
    ext_modules=[
        Extension(
            "cjson",
            sources=["cjson.cpp", "json_parser.cpp", "json_writer.cpp"],
            depends=[
                "python_ref.h",
                "json_parser.h",
                "json_writer.h",
                "utf8.h",
            ],
            language="c++",
            extra_compile_args=[
                "-std=c++20",
                "-O2",
                "-Wall",
                "-Wextra",
                "-Wpedantic",
            ],
        )
    ],
)
