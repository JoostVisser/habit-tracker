"""The test suite; helpers are imported as tests.<module>."""

import pytest

# Plain asserts in helper modules get pytest's detailed failure messages too.
# Register each new helper module with asserts here: registering the whole "tests"
# package warns, since it is already imported by now.
pytest.register_assert_rewrite("tests.assertions")
