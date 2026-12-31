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
#    error "This test must be compiled with MOCK_THREAD_SAFE defined"
#endif

#include <boost/atomic/atomic.hpp>
#include <boost/thread.hpp>
#include <boost/thread/barrier.hpp>
#include <atomic>

namespace {
MOCK_CLASS(my_mock)
{
    MOCK_METHOD(my_method, 1, int(int), my_tag)
};

MOCK_CLASS(registration_mock)
{
    MOCK_METHOD(first, 0, void())
    MOCK_METHOD(second, 0, void())
};

constexpr auto ITER_COUNT = 100000;    // Number of iterations done to trigger race
constexpr auto MAX_THREAD_COUNT = 100; // (max) number of threads run in parallel to trigger race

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
    for(int i = 0; i < MAX_THREAD_COUNT; ++i)
        group.create_thread(&create_class);
    group.join_all();
    CHECK_CALLS(MAX_THREAD_COUNT);
}

namespace {
void create_functor(int i)
{
    mock::detail::functor<void(int)> f;
    // Give other threads a chance to contend for the mutex between the two constructors.
    boost::this_thread::sleep(boost::posix_time::milliseconds(10));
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
    for(int i = 0; i < MAX_THREAD_COUNT; ++i)
        group.create_thread([i]() { create_functor(i); });
    group.join_all();
    CHECK_CALLS(MAX_THREAD_COUNT);
}

namespace {
void call_mock(my_mock& m, boost::atomic<int>& errors)
{
    MOCK_EXPECT(m.my_tag).once().with(3).returns(42);
    // BOOST_TEST is not thread-safe, so don't assert from the worker threads.
    // Collect the result and check it after join_all()
    if(m.my_method(3) != 42)
        ++errors;
}
} // namespace

BOOST_FIXTURE_TEST_CASE(mock_class_is_thread_safe, mock_error_fixture)
{
    my_mock m;
    std::atomic<int> errors{ 0 };
    boost::thread_group group;
    for(int i = 0; i < MAX_THREAD_COUNT; ++i)
        group.create_thread([&m, &errors]() { call_mock(m, errors); });
    group.join_all();
    BOOST_TEST(errors == 0);
    CHECK_CALLS(MAX_THREAD_COUNT);
}

BOOST_FIXTURE_TEST_CASE(reset_sees_completed_expectations_during_first_registration, mock_error_fixture)
{
    std::atomic<registration_mock*> current{ nullptr };
    boost::barrier done(2);
    boost::thread setup([&] {
        for(int i = 0; i < ITER_COUNT; ++i)
        {
            registration_mock* p;
            // Busy wait until main thread has created a new mock and is about to register an expectation
            do
            {
                boost::this_thread::yield();
                p = current.load();
            } while(!p);
            auto& m = *p;
            current = nullptr;
            // Race registration of the same function or of two functions sharing one object.
            if(i % 2 == 0)
                MOCK_EXPECT(m.first);
            else
                MOCK_EXPECT(m.second);
            done.wait();
        }
    });

    for(int i = 0; i < ITER_COUNT; ++i)
    {
        registration_mock m;
        current = &m;
        // Busy wait until worker thread is also about to register expectation
        while(current.load())
            boost::this_thread::yield();

        // Register this and reset right after, either can race with the other thread's registration.
        MOCK_EXPECT(m.first).once();
        mock::reset();
        done.wait();
        // -> once() expectation was always reset, the other thread's expectation (any number of calls)
        // may have happened before or after the reset. In any case there are no unfulfilled expectations.
        BOOST_TEST(MOCK_VERIFY(m.first));
    }
    setup.join();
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
    for(int i = 0; i < MAX_THREAD_COUNT; ++i)
        group.create_thread([&f]() { call_function(f); });
    group.join_all();
    CHECK_CALLS(MAX_THREAD_COUNT);
}

// Regression test for https://github.com/mat007/turtle/issues/145
// Updating the name on each call used to lock the function before the object.
// mock::verify() takes those locks in the opposite order -> ABBA deadlock
BOOST_FIXTURE_TEST_CASE(verify_is_thread_safe_with_concurrent_calls, mock_error_fixture)
{
    my_mock m;
    MOCK_EXPECT(m.my_tag).returns(42);

    std::atomic<bool> stop{ false };
    boost::barrier start(2);
    boost::thread caller([&] {
        start.wait();
        do
        {
            try
            {
                m.my_method(3);
            } catch(...)
            {}
        } while(!stop);
    });
    start.wait();
    for(int i = 0; i < ITER_COUNT; ++i)
        mock::verify();

    stop = true;
    caller.join();
    BOOST_TEST(mock::verify());
    // Ensure the caller thread actually ran and reset the non-deterministic count
    BOOST_TEST(mock_error_data.call_count > 0);
    mock_error_data.call_count = 0;
}

namespace {
MOCK_FUNCTION(free_func, 1, int(int))
} // namespace

// Equivalent test with a free function (registers directly with the root context)
BOOST_FIXTURE_TEST_CASE(verify_is_thread_safe_with_concurrent_free_function_calls, mock_error_fixture)
{
    MOCK_EXPECT(free_func).returns(42);

    std::atomic<bool> stop{ false };
    boost::barrier start(2);
    boost::thread caller([&] {
        start.wait();
        do
        {
            try
            {
                free_func(3);
            } catch(...)
            {}
        } while(!stop);
    });
    start.wait();
    for(int i = 0; i < ITER_COUNT; ++i)
        mock::verify();

    stop = true;
    caller.join();
    BOOST_TEST(mock::verify());
    // Ensure the caller thread actually ran and reset the non-deterministic count
    BOOST_TEST(mock_error_data.call_count > 0);
    mock_error_data.call_count = 0;
}

// Objects register with the root when their first method is configured and
// unregister on destruction. Both operations can race with global verification and must not deadlock.
BOOST_FIXTURE_TEST_CASE(verify_is_thread_safe_with_concurrent_mock_creation_and_destruction, mock_error_fixture)
{
    my_mock m;
    MOCK_EXPECT(m.my_tag).returns(42);

    boost::thread churn([&] {
        for(int i = 0; i < ITER_COUNT; ++i)
        {
            my_mock m2;
            MOCK_EXPECT(m2.my_tag).returns(42);
            m2.my_method(3);
        }
    });

    for(int i = 0; i < ITER_COUNT; ++i)
        mock::verify();

    churn.join();
    BOOST_TEST(mock::verify());
    CHECK_CALLS(ITER_COUNT);
}

// Verify no deadlock while one thread calls an existing mock and another creates and destroys mocks.
BOOST_FIXTURE_TEST_CASE(verify_is_thread_safe_with_concurrent_calls_and_mock_creation, mock_error_fixture)
{
    my_mock m;
    MOCK_EXPECT(m.my_tag).returns(42);

    std::atomic<bool> stop{ false };
    boost::barrier start(3);
    boost::thread caller([&] {
        start.wait();
        do
        {
            try
            {
                m.my_method(3);
            } catch(...)
            {}
        } while(!stop);
    });
    boost::thread churn([&] {
        start.wait();
        for(int i = 0; i < ITER_COUNT; ++i)
        {
            my_mock m2;
            MOCK_EXPECT(m2.my_tag).returns(42);
            m2.my_method(3);
        }
    });
    start.wait();
    for(int i = 0; i < ITER_COUNT; ++i)
        mock::verify();

    churn.join();
    stop = true;
    caller.join();
    BOOST_TEST(mock::verify());
    // Ensure the caller thread actually ran and reset the non-deterministic count
    BOOST_TEST(mock_error_data.call_count > ITER_COUNT);
    mock_error_data.call_count = 0;
}

// Reset while another thread creates, configures and destroys mock objects. Must not deadlock.
BOOST_FIXTURE_TEST_CASE(reset_is_thread_safe_with_concurrent_mock_creation_and_destruction, mock_error_fixture)
{
    my_mock m;
    MOCK_EXPECT(m.my_tag).returns(42);

    boost::thread churn([&] {
        for(int i = 0; i < ITER_COUNT; ++i)
        {
            my_mock configured;
            MOCK_EXPECT(configured.my_tag).returns(42);
            my_mock unconfigured; // must not register with the root context
        }
    });

    for(int i = 0; i < ITER_COUNT; ++i)
        mock::reset();

    churn.join();
    BOOST_TEST(mock::verify());
    CHECK_CALLS(0);
}

// Regression test: a mock object constructed inside a constraint or action
// (i.e. user code running while the function lock is held)
// must not deadlock against a concurrent mock::verify()
BOOST_FIXTURE_TEST_CASE(mock_creation_inside_a_constraint_is_thread_safe, mock_error_fixture)
{
    my_mock m;
    MOCK_EXPECT(m.my_tag)
      .with([](int) {
          // Constructed & destroyed while the function lock is held
          // But must NOT configure expectations if a verify/reset may be run concurrently!
          my_mock helper;
          return true;
      })
      .returns(42);

    std::atomic<bool> stop{ false };
    boost::barrier start(2);
    boost::thread caller([&] {
        start.wait();
        do
        {
            try
            {
                m.my_method(3);
            } catch(...)
            {}
        } while(!stop);
    });
    start.wait();
    for(int i = 0; i < ITER_COUNT; ++i)
        mock::verify();

    stop = true;
    caller.join();
    BOOST_TEST(mock::verify());
    // Ensure the caller thread actually ran and reset the non-deterministic count
    BOOST_TEST(mock_error_data.call_count > 0);
    mock_error_data.call_count = 0;
}

// Reporting an unexpected call under the function lock must not deadlock with mock::verify().
BOOST_FIXTURE_TEST_CASE(verify_is_thread_safe_with_concurrent_failing_calls, mock_error_fixture)
{
    my_mock m;
    MOCK_EXPECT(m.my_tag).once().returns(42);
    // Satisfy the expectation before verify() can report it as unfulfilled.
    BOOST_REQUIRE(m.my_method(3) == 42);

    std::atomic<bool> stop{ false };
    boost::barrier start(2);
    boost::thread caller([&] {
        start.wait();
        do
        {
            try
            {
                m.my_method(3);
            } catch(...)
            {}
        } while(!stop);
    });
    start.wait();
    for(int i = 0; i < ITER_COUNT; ++i)
        mock::verify();

    stop = true;
    caller.join();
    BOOST_TEST(mock_error_data.call_count == 1);
    BOOST_TEST(mock_error_data.error_count > 0);
    BOOST_TEST(mock_error_data.last_message == "unexpected call");
    mock_error_data.reset();
}

// Calls become unexpected once (a concurrent) mock::reset() clears the expectation.
BOOST_FIXTURE_TEST_CASE(reset_is_thread_safe_with_concurrent_failing_calls, mock_error_fixture)
{
    my_mock m;
    MOCK_EXPECT(m.my_tag).returns(42);

    std::atomic<bool> stop{ false };
    boost::barrier start(2), first_reset(2);
    boost::thread caller([&] {
        const auto call = [&] {
            try
            {
                m.my_method(3);
            } catch(...)
            {}
        };
        start.wait();
        call();
        first_reset.wait();
        do
            call();
        while(!stop);
    });
    start.wait();
    mock::reset();
    first_reset.wait();
    for(int i = 1; i < ITER_COUNT; ++i)
        mock::reset();

    stop = true;
    caller.join();
    BOOST_TEST(mock_error_data.error_count > 0);
    BOOST_TEST(mock_error_data.last_message == "unexpected call");
    mock_error_data.reset();
}
