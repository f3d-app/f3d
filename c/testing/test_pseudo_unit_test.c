#include "pseudo_unit_test.h"

static int returns_true(void)
{
  return 1;
}
static int returns_false(void)
{
  return 0;
}

int test_pseudo_unit_test()
{
  test_t meta = { 0, 0 };

  // bool true -> pass recorded
  {
    test_t t = { 0, 0 };
    test_bool(&t, "pass", 1);
    test_bool(&meta, "bool true -> pass_count=1", t.pass_count == 1);
    test_bool(&meta, "bool true -> fail_count=0", t.fail_count == 0);
  }

  // bool false -> fail recorded
  {
    test_t t = { 0, 0 };
    test_bool(&t, "fail", 0);
    test_bool(&meta, "bool false -> fail_count=1", t.fail_count == 1);
    test_bool(&meta, "bool false -> pass_count=0", t.pass_count == 0);
  }

  // int equality -> pass
  {
    test_t t = { 0, 0 };
    test_equality_int(&t, "equal", 5, 5);
    test_bool(&meta, "equal ints -> pass_count=1", t.pass_count == 1);
  }

  // int inequality -> fail
  {
    test_t t = { 0, 0 };
    test_equality_int(&t, "not equal", 3, 5);
    test_bool(&meta, "unequal ints -> fail_count=1", t.fail_count == 1);
  }

  // function returning true -> pass
  {
    test_t t = { 0, 0 };
    test_function(&t, "fn true", returns_true);
    test_bool(&meta, "fn returns true -> pass_count=1", t.pass_count == 1);
  }

  // function returning false -> fail
  {
    test_t t = { 0, 0 };
    test_function(&t, "fn false", returns_false);
    test_bool(&meta, "fn returns false -> fail_count=1", t.fail_count == 1);
  }

  // string equality -> pass
  {
    test_t t = { 0, 0 };
    const char* str1 = "DEADBEEFALIVEBEEF";
    test_equality_string(&t, "equal strings", str1, str1);
    test_bool(&meta, "equal strings -> pass_count=1", t.pass_count == 1);
  }

  // string inequality -> fail
  {
    test_t t = { 0, 0 };
    const char* str1 = "DEADBEEFALIVEBEEF";
    const char* str2 = "123456789/*";
    test_equality_string(&t, "unequal strings", str1, str2);
    test_bool(&meta, "unequal strings -> fail_count=1", t.fail_count == 1);
  }

  // test_result with no failures -> EXIT_SUCCESS
  {
    test_t t = { 0, 0 };
    test_bool(&t, "x", 1);
    test_bool(&meta, "result -> EXIT_SUCCESS when no failures", test_result(&t) == EXIT_SUCCESS);
  }

  // test_result with a failure -> EXIT_FAILURE
  {
    test_t t = { 0, 0 };
    test_bool(&t, "x", 0);
    test_bool(&meta, "result -> EXIT_FAILURE when has failures", test_result(&t) == EXIT_FAILURE);
  }

  // double equality -> pass
  {
    test_t t = { 0, 0 };
    test_equality_double(&t, "equal doubles", 1.0, 1.0);
    test_bool(&meta, "equal doubles -> pass_count=1", t.pass_count == 1);
  }

  // double inequality -> fail
  {
    test_t t = { 0, 0 };
    test_equality_double(&t, "unequal doubles", 1.0, 2.0);
    test_bool(&meta, "unequal doubles -> fail_count=1", t.fail_count == 1);
  }

  // bool with non-zero, non-1 value -> pass
  {
    test_t t = { 0, 0 };
    test_bool(&t, "nonzero", 2);
    test_bool(&meta, "bool nonzero -> pass_count=1", t.pass_count == 1);
  }

  // bool_msg true -> pass
  {
    test_t t = { 0, 0 };
    int r = test_bool_msg(&t, "msg pass", 1, "unused");
    test_bool(&meta, "bool_msg true -> pass_count=1", t.pass_count == 1);
    test_bool(&meta, "bool_msg true -> returns PASS", r == F3D_TEST_PASS);
  }

  // bool_msg false -> fail
  {
    test_t t = { 0, 0 };
    int r = test_bool_msg(&t, "msg fail", 0, "some message");
    test_bool(&meta, "bool_msg false -> fail_count=1", t.fail_count == 1);
    test_bool(&meta, "bool_msg false -> returns FAIL", r == F3D_TEST_FAIL);
  }

  // function NULL -> fail
  {
    test_t t = { 0, 0 };
    test_function(&t, "fn null", NULL);
    test_bool(&meta, "fn NULL -> fail_count=1", t.fail_count == 1);
  }

  // negative int equality -> pass
  {
    test_t t = { 0, 0 };
    test_equality_int(&t, "neg equal", -7, -7);
    test_bool(&meta, "equal negative ints -> pass_count=1", t.pass_count == 1);
  }

  // empty string equality -> pass; empty vs non-empty -> fail
  {
    test_t t = { 0, 0 };
    test_equality_string(&t, "empty equal", "", "");
    test_equality_string(&t, "empty vs non-empty", "", "a");
    test_bool(&meta, "empty strings -> pass_count=1", t.pass_count == 1);
    test_bool(&meta, "empty vs non-empty -> fail_count=1", t.fail_count == 1);
  }

  // very long unequal strings -> fail recorded (truncation-safe)
  {
    test_t t = { 0, 0 };
    char a[400], b[400];
    memset(a, 'a', sizeof(a) - 1);
    a[sizeof(a) - 1] = '\0';
    memset(b, 'b', sizeof(b) - 1);
    b[sizeof(b) - 1] = '\0';
    test_equality_string(&t, "long strings", a, b);
    test_bool(&meta, "long unequal strings -> fail_count=1", t.fail_count == 1);
  }

  // double within tolerance -> pass
  {
    test_t t = { 0, 0 };
    test_equality_double(&t, "within tol", 1.0, 1.0 + 1e-7);
    test_bool(&meta, "doubles within 1e-6 -> pass_count=1", t.pass_count == 1);
  }

  // double just outside tolerance -> fail
  {
    test_t t = { 0, 0 };
    test_equality_double(&t, "outside tol", 1.0, 1.0 + 1e-5);
    test_bool(&meta, "doubles outside 1e-6 -> fail_count=1", t.fail_count == 1);
  }

  // mixed results -> counts accumulate, result is failure
  {
    test_t t = { 0, 0 };
    test_bool(&t, "a", 1);
    test_bool(&t, "b", 0);
    test_bool(&t, "c", 1);
    test_bool(&meta, "mixed -> pass_count=2", t.pass_count == 2);
    test_bool(&meta, "mixed -> fail_count=1", t.fail_count == 1);
    test_bool(&meta, "mixed -> EXIT_FAILURE", test_result(&t) == EXIT_FAILURE);
  }

  // return values of equality helpers
  {
    test_t t = { 0, 0 };
    test_bool(&meta, "int eq returns PASS", test_equality_int(&t, "x", 1, 1) == F3D_TEST_PASS);
    test_bool(&meta, "int ne returns FAIL", test_equality_int(&t, "x", 1, 2) == F3D_TEST_FAIL);
    test_bool(
      &meta, "str ne returns FAIL", test_equality_string(&t, "x", "a", "b") == F3D_TEST_FAIL);
    test_bool(
      &meta, "dbl ne returns FAIL", test_equality_double(&t, "x", 1.0, 2.0) == F3D_TEST_FAIL);
  }

  return test_result(&meta);
}