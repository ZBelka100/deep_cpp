import json
import math
import random
import unittest

import cjson


class LoadsTest(unittest.TestCase):
    def test_scalars_and_exact_python_types(self):
        for text, expected in [
            ("null", None),
            ("false", False),
            ("true", True),
            ("0", 0),
            ("-0", 0),
            ("-42", -42),
            ("1.0", 1.0),
            ("-2.5e+3", -2500.0),
            ("1E-2", 0.01),
            ('""', ""),
            ('"hello"', "hello"),
        ]:
            with self.subTest(text=text):
                result = cjson.loads(text)
                self.assertEqual(result, expected)
                self.assertIs(type(result), type(expected))

    def test_nested_objects_empty_containers_and_whitespace(self):
        text = ' \r\n\t{"items": [1, null, true, {"x": []}], "empty": {}} \t'
        self.assertEqual(cjson.loads(text), json.loads(text))

    def test_duplicate_keys_keep_last_value_and_original_order(self):
        result = cjson.loads('{"a": 1, "b": 2, "a": {"x": 3}}')
        self.assertEqual(result, {"a": {"x": 3}, "b": 2})
        self.assertEqual(list(result), ["a", "b"])

    def test_large_integers_do_not_pass_through_double(self):
        for value in [2**53 + 1, 2**63, 2**64, -(2**100), 10**200 + 17]:
            with self.subTest(value=value):
                self.assertEqual(cjson.loads(str(value)), value)

    def test_negative_zero_and_finite_float_boundaries(self):
        result = cjson.loads("-0.0")
        self.assertEqual(math.copysign(1, result), -1)
        for text in [
            "1.7976931348623157e308",
            "2.2250738585072014e-308",
            "5e-324",
            "1e-999",
            "-1e-999",
        ]:
            with self.subTest(text=text):
                result = cjson.loads(text)
                expected = json.loads(text)
                self.assertEqual(result, expected)
                self.assertEqual(
                    math.copysign(1, result), math.copysign(1, expected)
                )
                self.assertEqual(cjson.loads("[" + text + ",0]"), [expected, 0])

    def test_unicode_escapes_and_utf8_bytes(self):
        examples = [
            '"Привет, 世界 😀"',
            r'"\u041f\u0440\u0438\u0432\u0435\u0442"',
            r'"\ud83d\ude00"',
            r'"\"\\\/\b\f\n\r\t\u0000"',
            '{"ключ😀": "значение\\n"}',
        ]
        for text in examples:
            with self.subTest(text=text):
                expected = json.loads(text)
                self.assertEqual(cjson.loads(text), expected)
                self.assertEqual(cjson.loads(text.encode("utf-8")), expected)

    def test_utf8_boundaries(self):
        for codepoint in [
            0x0000,
            0x007F,
            0x0080,
            0x07FF,
            0x0800,
            0xD7FF,
            0xE000,
            0xFFFF,
            0x10000,
            0x10FFFF,
        ]:
            with self.subTest(codepoint=hex(codepoint)):
                value = chr(codepoint)
                self.assertEqual(cjson.loads(json.dumps(value)), value)
                self.assertEqual(
                    cjson.dumps(value), json.dumps(value, ensure_ascii=False)
                )

    def test_long_strings_and_escape_boundaries(self):
        values = [
            "a" * 20000,
            "Привет 世界 😀 " * 2000,
            "\n" + "a" * 8192,
            "a" * 8192 + "\n",
            "a" * 4095 + '"\\\x00' + "b" * 4096,
            "a" * 4096 + "\n" + "Ж世😀" + "b" * 4097,
        ]
        for index, value in enumerate(values):
            with self.subTest(index=index):
                reference = json.dumps(value, ensure_ascii=False)
                self.assertEqual(cjson.dumps(value), reference)
                for text in [reference, json.dumps(value)]:
                    self.assertEqual(cjson.loads(text), value)
                    self.assertEqual(cjson.loads(text.encode("utf-8")), value)

    def test_invalid_strings_after_long_prefix(self):
        prefix = b'"' + b"a" * 8192
        for ending in [
            b"",
            b"\\",
            b'\x00"',
            b'\xff"',
            b'\xc2\\n"',
            b'\\n\x80"',
            b'\\ud800"',
        ]:
            with self.subTest(ending=ending):
                with self.assertRaises(ValueError):
                    cjson.loads(prefix + ending)

    def test_rejects_malformed_documents(self):
        examples = [
            "",
            " ",
            "[",
            "{",
            "[1",
            '{"a": 1',
            "[1,]",
            "[,1]",
            "[1,,2]",
            "[1 2]",
            '{"a":1,}',
            '{"a" 1}',
            '{"a":}',
            "{1:2}",
            "{'a':1}",
            "[True]",
            "[False]",
            "None",
            "undefined",
            "nul",
            "truefalse",
            "false0",
            "null null",
            "[]x",
            "{}[]",
            "// comment\n1",
            "/* comment */1",
            "\ufeff{}",
            "\v1",
            "1\f",
            '"unterminated',
            r'"bad\x20"',
            r'"\u123"',
            r'"\uXXXX"',
            '"abc"x',
            "[\x001]",
            "1.2]",
            "1.2,3",
            "1.2x",
            "1.2.3",
            "1.2\x00x",
        ]
        for text in examples:
            with self.subTest(text=text):
                with self.assertRaises(ValueError):
                    cjson.loads(text)

    def test_rejects_invalid_number_grammar_and_nonfinite_values(self):
        for text in [
            "-",
            "+1",
            "01",
            "-01",
            "00",
            ".1",
            "1.",
            "1e",
            "1e+",
            "1e-",
            "1e+-2",
            "0x10",
            "1_000",
            "--1",
            "NaN",
            "Infinity",
            "-Infinity",
            "1e999",
            "-1e999",
        ]:
            with self.subTest(text=text):
                with self.assertRaises(ValueError):
                    cjson.loads(text)

    def test_rejects_unescaped_control_characters(self):
        for code in range(32):
            with self.subTest(code=code):
                with self.assertRaises(ValueError):
                    cjson.loads('"before' + chr(code) + 'after"')

    def test_rejects_invalid_utf8_and_unpaired_surrogates(self):
        for text in [
            b'"\xff"',
            b'"\xc0\xaf"',
            b'"\xed\xa0\x80"',
            b'"\xf4\x90\x80\x80"',
            b'"\xe2\x82"',
            r'"\ud800"',
            r'"\udc00"',
            r'"\ud800\u0041"',
            r'"\ud800\ud800"',
            '"\ud800"',
        ]:
            with self.subTest(text=repr(text)):
                with self.assertRaises(ValueError):
                    cjson.loads(text)

    def test_deeply_nested_arrays_and_objects(self):
        depth = 256
        for opening, closing, key in [("[", "]", 0), ('{"item":', "}", "item")]:
            with self.subTest(opening=opening):
                result = cjson.loads(opening * depth + "0" + closing * depth)
                for _ in range(depth):
                    self.assertEqual(len(result), 1)
                    result = result[key]
                self.assertEqual(result, 0)

    def test_recursion_error_and_recovery(self):
        depth = 20000
        for opening, closing in [("[", "]"), ('{"item":', "}")]:
            with self.subTest(opening=opening):
                with self.assertRaises(RecursionError):
                    cjson.loads(opening * depth + "0" + closing * depth)
                self.assertEqual(
                    cjson.loads('{"items": [1, 2]}'), {"items": [1, 2]}
                )

    def test_rejects_non_string_inputs(self):
        for value in [None, 42, 1.5, [], {}, bytearray(b"[]")]:
            with self.subTest(value=value):
                with self.assertRaises(TypeError):
                    cjson.loads(value)


class DumpsTest(unittest.TestCase):
    def test_compact_format_order_and_builtin_types(self):
        value = {"a": [None, True, False, 1, "x"], "b": {}, "c": ()}
        self.assertEqual(
            cjson.dumps(value),
            '{"a":[null,true,false,1,"x"],"b":{},"c":[]}',
        )
        self.assertIs(type(cjson.dumps(value)), str)

    def test_dictionary_keys_are_not_hashed_again(self):
        class Key(str):
            hash_allowed = True

            def __hash__(self):
                if not self.hash_allowed:
                    raise RuntimeError("key was hashed during serialization")
                return super().__hash__()

        first = Key("first")
        nested = Key("nested")
        value = {first: {nested: [1, 2]}, "last": 3}
        first.hash_allowed = False
        nested.hash_allowed = False
        self.assertEqual(
            cjson.dumps(value), '{"first":{"nested":[1,2]},"last":3}'
        )

    def test_dictionary_subclass_uses_builtin_contents(self):
        class Mapping(dict):
            def __iter__(self):
                raise AssertionError("custom iterator must not be called")

            def items(self):
                raise AssertionError("custom items must not be called")

        value = Mapping(first=1, second={"third": 2})
        self.assertEqual(cjson.dumps(value), '{"first":1,"second":{"third":2}}')

    def test_unicode_is_preserved_and_controls_are_escaped(self):
        value = 'Привет, 世界 😀"\\/' + "".join(map(chr, range(32)))
        text = cjson.dumps(value)
        self.assertIn("Привет, 世界 😀", text)
        self.assertEqual(json.loads(text), value)
        self.assertFalse(any(chr(code) in text for code in range(32)))

    def test_integer_and_float_round_trips(self):
        for value in [
            0,
            -1,
            2**53 + 1,
            2**64,
            -(2**100),
            10**200 + 17,
            0.0,
            -0.0,
            0.1,
            1.7976931348623157e308,
            5e-324,
        ]:
            with self.subTest(value=value):
                result = json.loads(cjson.dumps(value))
                self.assertEqual(result, value)
                self.assertIs(type(result), type(value))
        self.assertEqual(math.copysign(1, json.loads(cjson.dumps(-0.0))), -1)

    def test_rejects_nonfinite_floats(self):
        for value in [math.nan, math.inf, -math.inf]:
            with self.subTest(value=value):
                with self.assertRaises(ValueError):
                    cjson.dumps({"nested": [value]})

    def test_rejects_unsupported_values_and_non_string_keys(self):
        for value in [b"bytes", {1, 2}, complex(1, 2), object(), iter([1])]:
            with self.subTest(value=value):
                with self.assertRaises(TypeError):
                    cjson.dumps(value)
        for key in [None, True, 1, 1.5, (1,), b"key"]:
            with self.subTest(key=key):
                with self.assertRaises(TypeError):
                    cjson.dumps({key: "value"})

    def test_rejects_surrogates_in_values_and_keys(self):
        for value in ["\ud800", "\udfff", {"\ud800": 1}, ["\udfff"]]:
            with self.subTest(value=repr(value)):
                with self.assertRaises(ValueError):
                    cjson.dumps(value)

    def test_cycles_are_errors_but_shared_children_are_valid(self):
        array = []
        array.append(array)
        mapping = {}
        mapping["self"] = mapping
        indirect = []
        indirect.append({"back": indirect})
        for value in [array, mapping, indirect]:
            with self.subTest(kind=type(value)):
                with self.assertRaises(ValueError):
                    cjson.dumps(value)
        child = {"values": [1, 2]}
        self.assertEqual(
            json.loads(cjson.dumps([child, child])), [child, child]
        )

    def test_deeply_nested_containers(self):
        depth = 256
        for container in [list, tuple, dict]:
            with self.subTest(container=container.__name__):
                value = 0
                for _ in range(depth):
                    value = (
                        {"item": value}
                        if container is dict
                        else container((value,))
                    )
                opening, closing = (
                    ('{"item":', "}") if container is dict else ("[", "]")
                )
                self.assertEqual(
                    cjson.dumps(value), opening * depth + "0" + closing * depth
                )

    def test_recursion_error_and_recovery(self):
        for container in [list, tuple, dict]:
            with self.subTest(container=container.__name__):
                value = 0
                for _ in range(20000):
                    value = (
                        {"item": value}
                        if container is dict
                        else container((value,))
                    )
                with self.assertRaises(RecursionError):
                    cjson.dumps(value)
                self.assertEqual(
                    cjson.dumps({"items": [1, 2]}), '{"items":[1,2]}'
                )

    def test_seeded_random_round_trips_against_standard_json(self):
        generator = random.Random(42)
        alphabet = 'abcXYZ"\\\n\t\x00абв世界😀'

        def value(depth):
            choice = generator.randrange(7 if depth else 5)
            if choice == 0:
                return None
            if choice == 1:
                return bool(generator.getrandbits(1))
            if choice == 2:
                return generator.randrange(-(2**100), 2**100)
            if choice == 3:
                return generator.uniform(-1e100, 1e100)
            if choice == 4:
                return "".join(
                    generator.choices(alphabet, k=generator.randrange(20))
                )
            if choice == 5:
                return [value(depth - 1) for _ in range(generator.randrange(5))]
            return {
                str(index) + generator.choice(alphabet): value(depth - 1)
                for index in range(generator.randrange(5))
            }

        for index in range(500):
            original = value(4)
            with self.subTest(index=index):
                reference = json.dumps(original, ensure_ascii=False)
                self.assertEqual(cjson.loads(reference), original)
                self.assertEqual(json.loads(cjson.dumps(original)), original)
                self.assertEqual(cjson.loads(cjson.dumps(original)), original)


class ArgumentsTest(unittest.TestCase):
    def test_public_api_contains_only_loads_and_dumps(self):
        names = {name for name in dir(cjson) if not name.startswith("_")}
        self.assertEqual(names, {"loads", "dumps"})

    def test_required_argument_and_extra_positional_arguments(self):
        for function, argument in [(cjson.loads, "[]"), (cjson.dumps, [])]:
            with self.subTest(function=function.__name__):
                with self.assertRaises(TypeError):
                    function()
                with self.assertRaises(TypeError):
                    function(argument, 2)
                with self.assertRaises(TypeError):
                    function(argument, 2, 3)

    def test_keyword_arguments_and_unknown_options(self):
        self.assertEqual(cjson.loads(text="[]"), [])
        self.assertEqual(cjson.dumps(obj=[]), "[]")
        for function, argument, name in [
            (cjson.loads, "[]", "text"),
            (cjson.dumps, [], "obj"),
        ]:
            with self.subTest(function=function.__name__):
                with self.assertRaises(TypeError):
                    function(argument, unknown=True)
                with self.assertRaises(TypeError):
                    function(argument, **{name: argument})


if __name__ == "__main__":
    unittest.main()
