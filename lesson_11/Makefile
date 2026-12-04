PYTHON ?= python3

.PHONY: all test clean
.DELETE_ON_ERROR:

all:
	$(PYTHON) setup.py build_ext --inplace

test: all
	$(PYTHON) -X dev -m unittest -v cjson_test $(TEST_ARGS)

clean:
	$(RM) -r build __pycache__ *.egg-info
	$(RM) cjson*.so cjson*.pyd
