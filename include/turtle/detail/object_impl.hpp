// http://turtle.sourceforge.net
//
// Copyright Mathieu Champlon 2012
//
// Distributed under the Boost Software License, Version 1.0.
// (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)

#ifndef MOCK_OBJECT_IMPL_HPP_INCLUDED
#define MOCK_OBJECT_IMPL_HPP_INCLUDED

#include "../config.hpp"
#include "child.hpp"
#include "context.hpp"
#include "mutex.hpp"
#include "parent.hpp"
#include "root.hpp"
#include "type_name.hpp"
#include <boost/optional.hpp>
#include <boost/test/utils/basic_cstring/basic_cstring.hpp>
#include <atomic>

namespace mock { namespace detail {
    class object_impl : public context, public verifiable, public std::enable_shared_from_this<object_impl>
    {
    public:
        object_impl() : mutex_(std::make_shared<mutex>()) {}

        ~object_impl()
        {
            // Unregister from the root context (only done here)
            // Registration happens on first use in add(...) below
            if(registered_.exchange(false))
                detail::root.remove(*this);
        }

        parent add(const void* /*p*/,
                   verifiable& v,
                   boost::unit_test::const_string instance,
                   boost::optional<type_name> type,
                   boost::unit_test::const_string name) override
        {
            parent result;
            {
                lock _(mutex_);
                children_[&v].update(parent_, instance, type, name);
                result = parent_;
            }
            // The root lock must not be acquired while holding our lock:
            // verify/reset acquire the root lock first and then ours, so the opposite order would deadlock
            if(!registered_.exchange(true))
                detail::root.add(*this);
            return result;
        }
        void add(verifiable& v) override
        {
            lock _(mutex_);
            group_.add(v);
        }
        void remove(verifiable& v) override
        {
            lock _(mutex_);
            group_.remove(v);
            children_.erase(&v);
        }

        void serialize(std::ostream& s, const verifiable& v) const override
        {
            lock _(mutex_);
            const auto it = children_.find(&v);
            if(it != children_.end())
                s << it->second;
            else
                s << "?";
        }

        bool verify() const override
        {
            lock _(mutex_);
            return group_.verify();
        }
        void reset() override
        {
            lock _(mutex_);
            std::shared_ptr<object_impl> guard;
            try
            {
                // Keep the instance alive during reset; throws if destruction is already in progress
                guard = shared_from_this();
            } catch(const std::bad_weak_ptr&)
            {
                // Concurrent destruction by another thread whose destructor is blocked on the root lock (held by our
                // caller). In that case there is nothing left to reset.
                return;
            }
            group_.reset();
        }

    private:
        group group_;
        parent parent_;
        std::map<const verifiable*, child> children_;
        const std::shared_ptr<mutex> mutex_;
        std::atomic<bool> registered_{ false };
    };
}} // namespace mock::detail

#endif // MOCK_OBJECT_IMPL_HPP_INCLUDED
