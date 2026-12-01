#ifndef LUABIND_CRTP_ITERATOR_HPP_INCLUDED
#define LUABIND_CRTP_ITERATOR_HPP_INCLUDED

#include <cstddef>
#include <iterator>

namespace luabind {
	namespace detail {

		template< typename CRTP, typename Category, typename ValueType, typename ReferenceType = ValueType&, typename DifferenceType = std::ptrdiff_t >
		class crtp_iterator
		{
		public:
			// std::iterator is deprecated since C++17; spell the traits out.
			using iterator_category = Category;
			using value_type        = ValueType;
			using difference_type   = DifferenceType;
			using pointer           = ValueType*;
			using reference         = ReferenceType;

			CRTP& operator++()
			{
				upcast().increment();
				return upcast();
			}

			CRTP operator++(int)
			{
				CRTP tmp(upcast());
				upcast().increment();
				return tmp;
			}

			bool operator==(const CRTP& rhs) const
			{
				return upcast().equal(rhs);
			}

			bool operator!=(const CRTP& rhs) const
			{
				return !upcast().equal(rhs);
			}

			reference operator*()
			{
				return upcast().dereference();
			}

			reference operator->()
			{
				return upcast().dereference();
			}

		private:
			CRTP& upcast() { return static_cast<CRTP&>(*this); }
			const CRTP& upcast() const { return static_cast<const CRTP&>(*this); }
		};

	}
}

#endif
