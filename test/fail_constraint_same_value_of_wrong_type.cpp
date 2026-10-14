// Copyright Alexander Grund 2026
//
// Distributed under the Boost Software License, Version 1.0.
// (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)

#include <turtle/mock.hpp>

MOCK_CLASS(my_class)
{
    MOCK_METHOD(my_method, 1, void(int), my_method)
};
void test_case()
{
    my_class c;
    float f = 42.f;
    MOCK_EXPECT(c.my_method).with(mock::same(f)); // f is float, method takes int
}
