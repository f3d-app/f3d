#include "pseudo_unit_test.h"

static int returns_bool_true(void)
{
  return F3D_TEST_PASS;
}
static int returns_bool_false(void)
{
  return F3D_TEST_FAIL;
}

int test_pseudo_unit_test()
{
  test_t test_global = { 0, 0 };

  // pass counters
  {
    test_t t_local = { 0, 0 };
    test_bool(&t_local, "pass", 1);
    test_bool(&test_global, "bool true -> pass_count=1", t_local.pass_count == 1);
    test_bool(&test_global, "bool true -> fail_count=0", t_local.fail_count == 0);
  }

  // fail counter
  {
    test_t t_local = { 0, 0 };
    test_bool(&t_local, "fail", 0);
    test_bool(&test_global, "bool false -> fail_count=1", t_local.fail_count == 1);
    test_bool(&test_global, "bool false -> pass_count=0", t_local.pass_count == 0);
  }

  {
    test_t test_local = { 0, 0 };
    test_bool(&test_local, "a", 1);
    test_bool(&test_local, "b", 0);
    test_bool(&test_local, "c", 1);

    test_bool(&test_global, "mixed -> pass_count=2", test_local.pass_count == 2);
    test_bool(&test_global, "mixed -> fail_count=1", test_local.fail_count == 1);
    test_bool(&test_global, "mixed -> EXIT_FAILURE", test_result(&test_local) == EXIT_FAILURE);
  }

  // validate test returns
  {
    test_t test_local = { 0, 0 };
    test_bool(&test_global, "int eq returns PASS",
      test_equality_int(&test_local, "x", 1, 1) == F3D_TEST_PASS);
    test_bool(&test_global, "int ne returns FAIL",
      test_equality_int(&test_local, "x", 1, 2) == F3D_TEST_FAIL);
    test_bool(&test_global, "str ne returns FAIL",
      test_equality_string(&test_local, "x", "a", "b") == F3D_TEST_FAIL);
    test_bool(&test_global, "dbl ne returns FAIL",
      test_equality_double(&test_local, "x", 1.0, 2.0) == F3D_TEST_FAIL);
  }

  {
    test_t t_local = { 0, 0 };
    test_equality_int(&t_local, "equal", 5, 5);
    test_bool(&test_global, "equal ints -> pass_count=1", t_local.pass_count == 1);
  }

  {
    test_t t_local = { 0, 0 };
    test_equality_int(&t_local, "not equal", 3, 5);
    test_bool(&test_global, "unequal ints -> fail_count=1", t_local.fail_count == 1);
  }

  {
    test_t t_local = { 0, 0 };
    test_function(&t_local, "fn true", returns_bool_true);
    test_bool(&test_global, "fn returns true -> pass_count=1", t_local.pass_count == 1);
  }

  {
    test_t t_local = { 0, 0 };
    test_function(&t_local, "fn false", returns_bool_false);
    test_bool(&test_global, "fn returns false -> fail_count=1", t_local.fail_count == 1);
  }

  {
    test_t test_local = { 0, 0 };
    const char* str1 = "DEADBEEFALIVEBEEF";
    test_equality_string(&test_local, "equal strings", str1, str1);
    test_bool(&test_global, "equal strings -> pass_count=1", test_local.pass_count == 1);
  }

  {
    test_t test_local = { 0, 0 };
    const char* str1 = "DEADBEEFALIVEBEEF";
    const char* str2 = "123456789/*";
    test_equality_string(&test_local, "unequal strings", str1, str2);
    test_bool(&test_global, "unequal strings -> fail_count=1", test_local.fail_count == 1);
  }

  // validate test_result for success
  {
    test_t test_local = { 0, 0 };
    test_bool(&test_local, "x", 1);
    test_bool(&test_global, "result -> EXIT_SUCCESS when no failures",
      test_result(&test_local) == EXIT_SUCCESS);
  }

  // validate test_result for failure
  {
    test_t test_local = { 0, 0 };
    test_bool(&test_local, "x", 0);
    test_bool(&test_global, "result -> EXIT_FAILURE when has failures",
      test_result(&test_local) == EXIT_FAILURE);
  }

  {
    test_t test_local = { 0, 0 };
    test_equality_double(&test_local, "equal doubles", 1.0, 1.0);
    test_bool(&test_global, "equal doubles -> pass_count=1", test_local.pass_count == 1);
  }

  {
    test_t test_local = { 0, 0 };
    test_equality_double(&test_local, "unequal doubles", 1.0, 2.0);
    test_bool(&test_global, "unequal doubles -> fail_count=1", test_local.fail_count == 1);
  }

  {
    test_t test_local = { 0, 0 };
    test_bool(&test_local, "nonzero", 2);
    test_bool(&test_global, "bool nonzero -> pass_count=1", test_local.pass_count == 1);
  }

  {
    test_t test_local = { 0, 0 };
    int r = test_bool_msg(&test_local, "msg pass", 1, "unused");
    test_bool(&test_global, "bool_msg true -> pass_count=1", test_local.pass_count == 1);
    test_bool(&test_global, "bool_msg true -> returns PASS", r == F3D_TEST_PASS);
  }

  {
    test_t test_local = { 0, 0 };
    int r = test_bool_msg(&test_local, "msg fail", 0, "some message");
    test_bool(&test_global, "bool_msg false -> fail_count=1", test_local.fail_count == 1);
    test_bool(&test_global, "bool_msg false -> returns FAIL", r == F3D_TEST_FAIL);
  }

  {
    test_t test_local = { 0, 0 };
    test_function(&test_local, "fn null", NULL);
    test_bool(&test_global, "fn NULL -> fail_count=1", test_local.fail_count == 1);
  }

  {
    test_t test_local = { 0, 0 };
    test_equality_int(&test_local, "neg equal", -7, -7);
    test_bool(&test_global, "equal negative ints -> pass_count=1", test_local.pass_count == 1);
  }

  {
    test_t test_local = { 0, 0 };
    test_equality_string(&test_local, "empty equal", "", "");
    test_equality_string(&test_local, "empty vs non-empty", "", "a");
    test_bool(&test_global, "empty strings -> pass_count=1", test_local.pass_count == 1);
    test_bool(&test_global, "empty vs non-empty -> fail_count=1", test_local.fail_count == 1);
  }

  {
    test_t test_local = { 0, 0 };
    char a[400], b[400];
    memset(a, 'a', sizeof(a) - 1);
    a[sizeof(a) - 1] = '\0';
    memset(b, 'b', sizeof(b) - 1);
    b[sizeof(b) - 1] = '\0';
    test_equality_string(&test_local, "long strings", a, b);
    test_bool(&test_global, "long unequal strings -> fail_count=1", test_local.fail_count == 1);
  }

  {
    test_t test_local = { 0, 0 };
    test_equality_double(&test_local, "within test_local", 1.0, 1.0 + 1e-7);
    test_bool(&test_global, "doubles within 1e-6 -> pass_count=1", test_local.pass_count == 1);
  }

  {
    test_t test_local = { 0, 0 };
    test_equality_double(&test_local, "outside test_local", 1.0, 1.0 + 1e-5);
    test_bool(&test_global, "doubles outside 1e-6 -> fail_count=1", test_local.fail_count == 1);
  }

  return test_result(&test_global);
}