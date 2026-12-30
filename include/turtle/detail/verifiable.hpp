// http://turtle.sourceforge.net
//
// Copyright Mathieu Champlon 2008
//
// Distributed under the Boost Software License, Version 1.0.
// (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)

#ifndef MOCK_VERIFIABLE_HPP_INCLUDED
#define MOCK_VERIFIABLE_HPP_INCLUDED

#include "../config.hpp"
#include "context.hpp"
#include "mutex.hpp"

namespace mock { namespace detail {
    class verifiable
    {
    public:
        verifiable() = default;
        verifiable(const verifiable&) = delete;
        verifiable& operator=(const verifiable&) = delete;
        virtual ~verifiable() = default;

        virtual bool verify() const = 0;

        virtual void reset() = 0;

    protected:
        // Call without holding the child lock.
        void register_with(context& c)
        {
            const auto register_child = [&] {
                c.add(*this);
                context_ = &c;
            };
#ifdef MOCK_THREAD_SAFE
            call_once(registration_, register_child);
#else
            if(!context_)
                register_child();
#endif
        }

        // Remove the child before the derived destructor releases its members.
        void unregister()
        {
            if(context_)
                context_->remove(*this);
        }

    private:
#ifdef MOCK_THREAD_SAFE
        once_flag registration_{};
#endif
        context* context_ = nullptr;
    };
}} // namespace mock::detail

#endif // MOCK_VERIFIABLE_HPP_INCLUDED
