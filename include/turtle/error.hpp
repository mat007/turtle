// http://turtle.sourceforge.net
//
// Copyright Mathieu Champlon 2008
// Copyright Alexander Grund 2026
//
// Distributed under the Boost Software License, Version 1.0.
// (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)

#ifndef MOCK_ERROR_HPP_INCLUDED
#define MOCK_ERROR_HPP_INCLUDED

#include "config.hpp"
#ifdef MOCK_USE_BOOST_TEST
#    include "exception.hpp"
#    include <boost/exception/enable_current_exception.hpp>
#    include <boost/test/framework.hpp>
#    include <boost/test/test_tools.hpp>
#    include <boost/test/unit_test_suite.hpp>
#    include <boost/version.hpp>

namespace mock {
/// Default error policy that forwards mock results to Boost.Test
template<typename Result>
struct error
{
    /// Mark the current Boost.Test unit as aborted and throw to stop the test
    static Result abort()
    {
        boost::unit_test::framework::test_unit_aborted(boost::unit_test::framework::current_test_case());
        throw boost::enable_current_exception(exception());
    }

    /// Record a successful assertion checkpoint in Boost.Test
    static void pass(const char* file, int line)
    {
        boost::unit_test::unit_test_log.set_checkpoint(file, static_cast<std::size_t>(line));
    }

    /// Record a failed assertion with the given message and context in Boost.Test
    template<typename Context>
    static void fail(const char* message, const Context& context, const char* file = "unknown location", int line = 0)
    {
        boost::unit_test::framework::assertion_result(boost::unit_test::AR_FAILED);
        boost::unit_test::unit_test_log << boost::unit_test::log::begin(file, static_cast<std::size_t>(line))
                                        << boost::unit_test::log_all_errors << message << ": " << context
                                        << boost::unit_test::log::end();
    }

    /// Record that a mock expectation was fulfilled in Boost.Test
    template<typename Context>
    static void call(const Context& context, const char* file, int line)
    {
        boost::unit_test::framework::assertion_result(boost::unit_test::AR_PASSED);
        boost::unit_test::unit_test_log << boost::unit_test::log::begin(file, static_cast<std::size_t>(line))
                                        << boost::unit_test::log_successful_tests
                                        << "mock expectation fulfilled: " << context << boost::unit_test::log::end();
    }
};
} // namespace mock

#endif // MOCK_USE_BOOST_TEST

#endif // MOCK_ERROR_HPP_INCLUDED
