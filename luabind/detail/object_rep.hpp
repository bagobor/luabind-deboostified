// Copyright (c) 2003 Daniel Wallin and Arvid Norberg

// Permission is hereby granted, free of charge, to any person obtaining a
// copy of this software and associated documentation files (the "Software"),
// to deal in the Software without restriction, including without limitation
// the rights to use, copy, modify, merge, publish, distribute, sublicense,
// and/or sell copies of the Software, and to permit persons to whom the
// Software is furnished to do so, subject to the following conditions:

// The above copyright notice and this permission notice shall be included
// in all copies or substantial portions of the Software.

// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF
// ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED
// TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A
// PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT
// SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR
// ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN
// ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE
// OR OTHER DEALINGS IN THE SOFTWARE.


#ifndef LUABIND_OBJECT_REP_HPP_INCLUDED
#define LUABIND_OBJECT_REP_HPP_INCLUDED

#include <luabind/config.hpp>
#include <luabind/detail/class_rep.hpp>
#include <luabind/detail/instance_holder.hpp>
#include <luabind/detail/ref.hpp>
#include <cstddef>
#include <cstdlib>
#include <new>

namespace luabind {
	namespace detail {

		// The alignment Lua guarantees for userdata memory (LUAI_MAXALIGN in
		// PUC Lua). LuaJIT's allocator gives 8 bytes, which also covers this.
		// Anything constructed directly in a userdata must not need more.
		union lua_userdata_alignment
		{
			double d;
			void* p;
			long l;
			long long ll;
		};

		void finalize(lua_State* L, class_rep* crep);

		// this class is allocated inside lua for each pointer.
		// it contains the actual c++ object-pointer.
		// it also tells if it is const or not.
		class LUABIND_API object_rep
		{
		public:
			object_rep(instance_holder* instance, class_rep* crep);
			~object_rep();

			const class_rep* crep() const { return m_classrep; }
			class_rep* crep() { return m_classrep; }

			void set_instance(instance_holder* instance) { m_instance = instance; }

			// Keeps the value at patient_index alive as long as the object_rep
			// userdata at self_index. The reference lives in the userdata's
			// user value, so the garbage collector can collect cycles.
			void add_dependency(lua_State* L, int self_index, int patient_index);

			std::pair<void*, int> get_instance(class_id target) const
			{
				if(m_instance == 0)
					return std::pair<void*, int>(nullptr, -1);
				return m_instance->get(m_classrep->casts(), target);
			}

			bool is_const() const
			{
				return m_instance && m_instance->pointee_const();
			}

			void release()
			{
				if(m_instance)
					m_instance->release();
			}

			// Storage for the instance holder: the buffer inside this object
			// when it fits, the heap otherwise.
			void* allocate(std::size_t size, std::size_t alignment = alignof(std::max_align_t))
			{
				if(size <= sizeof(m_instance_buffer) && alignment <= alignof(lua_userdata_alignment)) {
					return m_instance_buffer;
				}
				if(alignment <= alignof(std::max_align_t)) {
					return std::malloc(size);
				}
				m_heap_alignment = alignment;
				return ::operator new(size, std::align_val_t(alignment));
			}

			void deallocate(void* storage)
			{
				if(storage == static_cast<void*>(m_instance_buffer)) {
					return;
				}
				if(m_heap_alignment != 0) {
					::operator delete(storage, std::align_val_t(m_heap_alignment));
					m_heap_alignment = 0;
				}
				else {
					std::free(storage);
				}
			}

		private:
			object_rep(object_rep const&) = delete;
			void operator=(object_rep const&) = delete;

			instance_holder* m_instance;
			// Aligned only as much as Lua aligns the userdata this object
			// lives in. std::aligned_storage<32> asked for 16 bytes on x86-64,
			// which LuaJIT does not provide.
			alignas(lua_userdata_alignment) unsigned char m_instance_buffer[32];
			std::size_t m_heap_alignment = 0; // non-zero: holder allocated with aligned new
			class_rep* m_classrep; // the class information about this object's type
		};

		static_assert(alignof(object_rep) <= alignof(lua_userdata_alignment),
			"object_rep is constructed in a Lua userdata and cannot need more alignment than Lua gives");

		template<class T>
		struct delete_s
		{
			static void apply(void* ptr)
			{
				delete static_cast<T*>(ptr);
			}
		};

		template<class T>
		struct destruct_only_s
		{
			static void apply(void* ptr)
			{
				// Removes unreferenced formal parameter warning on VC7.
				(void)ptr;
#ifndef NDEBUG
				int completeness_check[sizeof(T)];
				(void)completeness_check;
#endif
				static_cast<T*>(ptr)->~T();
			}
		};

		LUABIND_API object_rep* get_instance(lua_State* L, int index);
		LUABIND_API void push_instance_metatable(lua_State* L);
		LUABIND_API object_rep* push_new_instance(lua_State* L, class_rep* cls);

	}	// namespace detail

}	// namespace luabind

#endif // LUABIND_OBJECT_REP_HPP_INCLUDED

