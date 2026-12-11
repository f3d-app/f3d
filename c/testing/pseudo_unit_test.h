#pragma once

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define F3D_TEST_PASS 1
#define F3D_TEST_FAIL 0

typedef int (*f3d_test_fn_t)(void);

typedef struct
{
  unsigned int pass_count;
  unsigned int fail_count;
} test_t;

static void record(int flag, test_t* test, const char* lable, const char* message)
{
  if (flag == F3D_TEST_PASS)
  {
    test->pass_count++;
    printf("\u2714 %s\n", lable);
  }
  else
  {
    test->fail_count++;
    if (message && message[0] != '\0')
    {
      fprintf(stderr, "\u2718 %s: %s\n", lable, message);
    }
    else
    {
      fprintf(stderr, "\u2718 %s\n", lable);
    }
  }
}

static int test_bool(test_t* test, const char* lable, int flag)
{
  if (flag == 0)
  {
    record(F3D_TEST_FAIL, test, lable, NULL);
    return F3D_TEST_FAIL;
  }
  record(F3D_TEST_PASS, test, lable, NULL);
  return F3D_TEST_PASS;
}

static int test_bool_msg(test_t* test, const char* lable, int flag, const char* msg)
{
  if (flag == 0)
  {
    record(F3D_TEST_FAIL, test, lable, msg);
    return F3D_TEST_FAIL;
  }
  record(F3D_TEST_PASS, test, lable, msg);
  return F3D_TEST_PASS;
}

static int test_equality_int(test_t* test, const char* lable, int a, int b)
{
  if (a == b)
  {
    record(F3D_TEST_PASS, test, lable, NULL);
    return F3D_TEST_PASS;
  }
  char message[64];
  snprintf(message, sizeof(message), "%d != %d", a, b);
  record(F3D_TEST_FAIL, test, lable, message);
  return F3D_TEST_FAIL;
}

static int test_equality_string(test_t* test, const char* lable, const char* str1, const char* str2)
{
  if (strcmp(str1, str2) == 0)
  {
    record(F3D_TEST_PASS, test, lable, NULL);
    return F3D_TEST_PASS;
  }
  // srting max char 100 in logs they may appear same
  char message[256];
  snprintf(message, sizeof(message), "\"%.100s\" != \"%.100s\"", str1, str2);
  record(F3D_TEST_FAIL, test, lable, message);
  return F3D_TEST_FAIL;
}

static int test_equality_double(test_t* test, const char* lable, double a, double b)
{
  if (fabs(a - b) < 1e-6)
  {
    record(F3D_TEST_PASS, test, lable, NULL);
    return F3D_TEST_PASS;
  }
  char message[64];
  snprintf(message, sizeof(message), "%g != %g", a, b);
  record(F3D_TEST_FAIL, test, lable, message);
  return F3D_TEST_FAIL;
}

static int test_function(test_t* test, const char* lable, f3d_test_fn_t fn)
{
  int flag;
  char* message;
  if (fn == NULL)
  {
    flag = F3D_TEST_FAIL;
    message = "Function Provided Is Null";
  }
  else
  {
    flag = fn();
    message = NULL;
  }

  return test_bool_msg(test, lable, flag, message);
}

static int test_result(test_t* test)
{
  return test->fail_count == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}