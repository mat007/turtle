// http://turtle.sourceforge.net
//
// Copyright Mathieu Champlon 2008
// Copyright Alexander Grund 2020-2026
//
// Distributed under the Boost Software License, Version 1.0.
// (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)

#ifndef MOCK_CONSTRAINT_HPP_INCLUDED
#define MOCK_CONSTRAINT_HPP_INCLUDED

#include "config.hpp"
#include "detail/constraint.hpp"
#include <boost/preprocessor/control/if.hpp>
#include <boost/preprocessor/repetition/enum_binary_params.hpp>
#include <boost/preprocessor/variadic/size.hpp>

/// Define a custom constraint named `Name` evaluated by the given expression on the actual argument
/// MOCK_CONSTRAINT(Name, [param1, param2, ...], expression)
///
/// It can take any number of parameters to be used by the expression.
/// E.g. `MOCK_CONSTRAINT(in_range, low, high, actual >= low && actual <= high)`
/// which can then be used like `MOCK_EXPECT(c.method).with(in_range(5, 10))`
#define MOCK_CONSTRAINT(Name, ...) MOCK_CONSTRAINT_AUX(Name, BOOST_PP_VARIADIC_SIZE(__VA_ARGS__), (__VA_ARGS__))

/// Define a custom constraint named `Name`, taking `n` parameters with names given as `Params`-tuple
/// and evaluates the given expression on the actual argument
/// MOCK_CONSTRAINT_EXT(Name, (param1, param2, ...), expression)
#define MOCK_CONSTRAINT_EXT(Name, n, Params, Expr) \
    BOOST_PP_IF(n, MOCK_NARY_CONSTRAINT, MOCK_UNARY_CONSTRAINT)(Name, n, Params, Expr)

namespace mock {
/// Wraps a constraint functor; constraints can be combined with &&, || and negated with !
template<typename Constraint>
struct constraint
{
    constraint() {}
    constraint(const Constraint& c) : c_(c) {}
    Constraint c_;
};

/// Combine two constraints so the result passes when either operand passes
template<typename Lhs, typename Rhs>
const constraint<detail::or_<Lhs, Rhs>> operator||(const constraint<Lhs>& lhs, const constraint<Rhs>& rhs)
{
    return detail::or_<Lhs, Rhs>(lhs.c_, rhs.c_);
}

/// Combine two constraints so the result passes when both operands pass
template<typename Lhs, typename Rhs>
const constraint<detail::and_<Lhs, Rhs>> operator&&(const constraint<Lhs>& lhs, const constraint<Rhs>& rhs)
{
    return detail::and_<Lhs, Rhs>(lhs.c_, rhs.c_);
}

/// Negate a constraint so the result passes when the original fails
template<typename Constraint>
const constraint<detail::not_<Constraint>> operator!(const constraint<Constraint>& c)
{
    return detail::not_<Constraint>(c.c_);
}
} // namespace mock

#endif // MOCK_CONSTRAINT_HPP_INCLUDED
