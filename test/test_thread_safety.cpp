// http://turtle.sourceforge.net
//
// Copyright Mathieu Champlon 2008
// Copyright 2026 Alexander Grund
//
// Distributed under the Boost Software License, Version 1.0.
// (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)

#include "mock_error.hpp"
#include <turtle/mock.hpp>

#ifndef MOCK_THREAD_SAFE
#error "This test must be compiled with MOCK_THREAD_SAFE defined"
#endif

#include <atomic>
#include <boost/atomic/atomic.hpp>
#include <boost/thread.hpp>

namespace {
MOCK_CLASS(my_mock)
{
    MOCK_METHOD(my_method, 1, int(int), my_tag)
};
} // namespace

namespace {
void create_class()
{
    my_mock m;
    MOCK_EXPECT(m.my_tag).once().with(3).returns(42);
    try
    {
        m.my_method(3);
    } catch(...)
    {}
}
} // namespace

BOOST_FIXTURE_TEST_CASE(mock_class_creation_is_thread_safe, mock_error_fixture)
{
    boost::thread_group group;
    for(int i = 0; i < 100; ++i)
        group.create_thread(&create_class);
    group.join_all();
    CHECK_CALLS(100);
}

namespace {
void create_functor(int i)
{
    mock::detail::functor<void(int)> f;
    boost::this_thread::sleep(boost::posix_time::milliseconds(100));
    mock::detail::functor<void(int)> f_mock;
    MOCK_EXPECT(f).once().with(i);
    try
    {
        f(i);
    } catch(...)
    {}
}
} // namespace

BOOST_FIXTURE_TEST_CASE(mock_functor_creation_is_thread_safe, mock_error_fixture)
{
    boost::thread_group group;
    for(int i = 0; i < 100; ++i)
        group.create_thread([i]() { create_functor(i); });
    group.join_all();
    CHECK_CALLS(100);
}

namespace {
void call_mock(my_mock& m, boost::atomic<int>& errors)
{
    MOCK_EXPECT(m.my_tag).once().with(3).returns(42);
    // BOOST_TEST is not thread-safe, so don't assert from the worker threads
    // collect the result and check it after join_all()
    if(m.my_method(3) != 42)
        ++errors;
}
} // namespace

BOOST_FIXTURE_TEST_CASE(mock_class_is_thread_safe, mock_error_fixture)
{
    my_mock m;
    boost::atomic<int> errors{ 0 };
    boost::thread_group group;
    for(int i = 0; i < 100; ++i)
        group.create_thread([&m, &errors]() { call_mock(m, errors); });
    group.join_all();
    BOOST_TEST(errors == 0);
    CHECK_CALLS(100);
}

namespace {
void call_function(mock::detail::function<int()>& f)
{
    f.expect().once().returns(0);
    try
    {
        f();
    } catch(...)
    {}
}
} // namespace

BOOST_FIXTURE_TEST_CASE(function_is_thread_safe, mock_error_fixture)
{
    mock::detail::function<int()> f;
    boost::thread_group group;
    for(int i = 0; i < 100; ++i)
        group.create_thread([&f]() { call_function(f); });
    group.join_all();
    CHECK_CALLS(100);
}
