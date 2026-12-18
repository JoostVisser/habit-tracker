"""The test suite; helpers are imported as tests.<module>."""

import pytest

# Plain asserts in helper modules get pytest's detailed failure messages too.
pytest.register_assert_rewrite("tests.assertions")
