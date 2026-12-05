// Copyright (c) 2026, Matthew Bentley (mattreecebentley@gmail.com) www.plflib.org

// Computing For Good License v1.02 (https://plflib.org/computing_for_good_license.htm):
// This code is provided 'as-is', without any express or implied warranty. In no event will the authors be held liable for any damages arising from the use of this code.
//
// Permission is granted to use this code by anyone and for any purpose, including commercial applications, and to alter it and redistribute it freely, subject to the following restrictions:
//
// 1. 	The origin of this code must not be misrepresented; you must not claim that you wrote the original code. If you use this code in software, an acknowledgement in the product documentation would be appreciated but is not required.
// 2. 	Altered code versions must be plainly marked as such, and must not be misrepresented as being the original code.
// 3. 	This notice may not be removed or altered from any code distribution, including altered code versions.
// 4. 	This code and altered code versions may not be used by groups, companies, individuals or in software whose primary or partial purpose is to:
// 	 a.	 Promote addiction.
// 	 b.	 Cause harm to, or violate the rights of, other sentient beings.
// 	 c.	 Distribute, obtain or utilize software, media or other materials without the consent of the owners.
// 	 d.	 Deliberately spread misinformation or encourage dishonesty.
// 	 e.	 Pursue personal profit at the cost of broad-scale environmental harm.



#ifndef PLF_BITSETB_H
#define PLF_BITSETB_H


#ifndef PLF_COMPILER_DEFINES
	#define PLF_BITSETB_DEFINES // ie. No encapsulating unit/class has previously defined the compiler feature macros in plf_tools.h below, so allow this header to undefine them at it's end.
#endif

#define PLF_INCLUDE_BIT_TOOLS
#define PLF_INCLUDE_TOOLS
#include "plf_tools.h"



#define PLF_TYPE_BITWIDTH (sizeof(storage_type) * 8)
#define PLF_ARRAY_CAPACITY_CALC(bitset_size) ((bitset_size + PLF_TYPE_BITWIDTH - 1) / PLF_TYPE_BITWIDTH) // ie. round up to nearest unit of storage
#define PLF_ARRAY_CAPACITY ((total_size + PLF_TYPE_BITWIDTH - 1) / PLF_TYPE_BITWIDTH)
#define PLF_ARRAY_CAPACITY_BITS (PLF_ARRAY_CAPACITY * PLF_TYPE_BITWIDTH)
#define PLF_ARRAY_CAPACITY_BYTES (PLF_ARRAY_CAPACITY * sizeof(storage_type))



#include <cmath> // log10
#include <cassert>
#include <memory> // std::uninitialized_copy, allocator
#include <string>	// std::basic_string
#include <stdexcept> // std::out_of_range
#include <limits>  // std::numeric_limits
#include <ostream>
#include <cstring>	// memset, size_t
#include <algorithm> // std::equal, std::copy


namespace plf
{


template<bool user_supplied_buffer = false, typename storage_type = std::size_t, class allocator_type = std::allocator<storage_type>, bool hardened = false>
class bitsetb : private allocator_type // Empty base class optimisation - inheriting allocator functions
{
private:
	typedef std::size_t size_type;

	storage_type *buffer;
	size_type total_size;

	// See plf::bitset code for explanation of these functions and their purpose:

	PLF_CONSTFUNC storage_type last_word_with_overflow_set() const PLF_NOEXCEPT
	{ // return the final storage_type with all bits > size set to 1
		return static_cast<storage_type>(buffer[PLF_ARRAY_CAPACITY - 1] | ~(std::numeric_limits<storage_type>::max() >> (PLF_ARRAY_CAPACITY_BITS - total_size)));
	}



	PLF_CONSTFUNC void set_overflow_to_zero() PLF_NOEXCEPT
	{ // set all bits > size to 0
		buffer[PLF_ARRAY_CAPACITY - 1] &= static_cast<storage_type> (std::numeric_limits<storage_type>::max() >> (PLF_ARRAY_CAPACITY_BITS - total_size));
	}



	PLF_CONSTFUNC void check_index_is_within_size(const size_type index) const
	{
		if PLF_CONSTFUNC (hardened)
		{
			if (index >= total_size)
			{
				#ifdef PLF_EXCEPTIONS_SUPPORT
					throw std::out_of_range("Index larger than size of bitset");
				#else
					std::terminate();
				#endif
			}
		}
	}


public:

	PLF_CONSTFUNC bitsetb(const size_type size, storage_type * const supplied_buffer = NULL):
		buffer((user_supplied_buffer) ? supplied_buffer : PLF_ALLOCATE(allocator_type, *this, PLF_ARRAY_CAPACITY_CALC(size), this)),
		total_size(size)
	{
		reset();
	}



	PLF_CONSTFUNC bitsetb(const bitsetb &source, storage_type * const supplied_buffer = NULL):
		#ifdef PLF_CPP11_SUPPORT
			allocator_type(std::allocator_traits<allocator_type>::select_on_container_copy_construction(source)),
		#else
			allocator_type(source),
		#endif
		buffer((user_supplied_buffer) ? supplied_buffer : PLF_ALLOCATE(allocator_type, *this, PLF_ARRAY_CAPACITY_CALC(source.total_size), this)),
		total_size(source.total_size)
	{
		std::uninitialized_copy(source.buffer, source.buffer + PLF_ARRAY_CAPACITY_CALC(source.total_size), buffer);
		set_overflow_to_zero();
	}



	PLF_CONSTFUNC ~bitsetb() PLF_NOEXCEPT
	{
		if PLF_CONSTEXPR (!user_supplied_buffer)
		{
			PLF_DEALLOCATE(allocator_type, *this, buffer, PLF_ARRAY_CAPACITY_CALC(total_size));
		}
	}



	#ifdef PLF_MOVE_SEMANTICS_SUPPORT
		PLF_CONSTFUNC bitsetb(bitsetb &&source) PLF_NOEXCEPT:
			buffer(source.buffer),
			total_size(source.total_size)
		{
			source.buffer = NULL;
			source.total_size = 0;
		}
	#endif



	PLF_CONSTFUNC bool operator [] (const size_type index) const
	{
		if PLF_CONSTEXPR (hardened) check_index_is_within_size(index);
		return static_cast<bool>((buffer[index / PLF_TYPE_BITWIDTH] >> (index % PLF_TYPE_BITWIDTH)) & storage_type(1));
	}



	PLF_CONSTFUNC bool test(const size_type index) const
	{
		if PLF_CONSTEXPR (!hardened) check_index_is_within_size(index); // If hardened, will be checked in []
		return operator [](index);
	}



	PLF_CONSTFUNC void set() PLF_NOEXCEPT
	{
		#ifdef PLF_CPP20_SUPPORT
			if PLF_CONSTEVAL
			{
				std::fill_n(buffer, PLF_ARRAY_CAPACITY, std::numeric_limits<storage_type>::max()); // fill_n is very slow compared to memset under gcc, particularly in debug mode, but memset isn't constexpr
			}
			else
		#endif
		{
			std::memset(buffer, std::numeric_limits<unsigned char>::max(), PLF_ARRAY_CAPACITY_BYTES);
		}

		set_overflow_to_zero();
	}



	PLF_CONSTFUNC void set(const size_type index)
	{
		if PLF_CONSTFUNC (hardened) check_index_is_within_size(index);
		buffer[index / PLF_TYPE_BITWIDTH] |= storage_type(1) << (index % PLF_TYPE_BITWIDTH);
	}



	PLF_CONSTFUNC void set(const size_type index, const bool value)
	{
		if PLF_CONSTFUNC (hardened) check_index_is_within_size(index);

 		const size_type word_index = index / PLF_TYPE_BITWIDTH, shift = index % PLF_TYPE_BITWIDTH;
		buffer[word_index] = (buffer[word_index] & ~(storage_type(1) << shift)) | (static_cast<storage_type>(value) << shift);
	}



	PLF_CONSTFUNC void set_range(const size_type begin, const size_type end)
	{
		if PLF_CONSTEXPR (hardened)
		{
			check_index_is_within_size(begin);
			check_index_is_within_size(end);
		}

		if (begin == end)
		#ifdef PLF_CPP20_SUPPORT
			[[unlikely]]
		#endif
		{
			return;
		}

		const size_type begin_type_index = begin / PLF_TYPE_BITWIDTH, end_type_index = (end - 1) / PLF_TYPE_BITWIDTH, begin_subindex = begin % PLF_TYPE_BITWIDTH, distance_to_end_storage = (PLF_TYPE_BITWIDTH - (end % PLF_TYPE_BITWIDTH)) % PLF_TYPE_BITWIDTH;

		if (begin_type_index != end_type_index) // ie. if first and last bit to be set are not in the same storage_type unit
		{
			// Write first storage_type:
			buffer[begin_type_index] |= std::numeric_limits<storage_type>::max() << begin_subindex;

			// Fill all intermediate storage_type's (if any):
			#ifdef PLF_CPP20_SUPPORT
				if PLF_CONSTEVAL
				{
					std::fill_n(buffer + begin_type_index + 1, (end_type_index - 1) - begin_type_index, std::numeric_limits<storage_type>::max());
				}
				else
			#endif
			{
				std::memset(buffer + begin_type_index + 1, std::numeric_limits<unsigned char>::max(), ((end_type_index - 1) - begin_type_index) * sizeof(storage_type));
			}

			// Write last storage_type:
			buffer[end_type_index] |= std::numeric_limits<storage_type>::max() >> distance_to_end_storage;
		}
		else
		{
			buffer[begin_type_index] |= (std::numeric_limits<storage_type>::max() << begin_subindex) & (std::numeric_limits<storage_type>::max() >> distance_to_end_storage);
		}
	}



	PLF_CONSTFUNC void set_range(const size_type begin, const size_type end, const bool value)
	{
		if (value)
		{
			set_range(begin, end);
		}
		else
		{
			reset_range(begin, end);
		}
	}



	PLF_CONSTFUNC void reset() PLF_NOEXCEPT
	{
		#ifdef PLF_CPP20_SUPPORT
			if PLF_CONSTEVAL
			{
				std::fill_n(buffer, PLF_ARRAY_CAPACITY, 0);
			}
			else
		#endif
		{
			std::memset(buffer, 0, PLF_ARRAY_CAPACITY_BYTES);
		}
	}



	PLF_CONSTFUNC void reset(const size_type index)
	{
		if PLF_CONSTFUNC (hardened) check_index_is_within_size(index);
		buffer[index / PLF_TYPE_BITWIDTH] &= static_cast<storage_type>(~(storage_type(1) << (index % PLF_TYPE_BITWIDTH)));
	}



	PLF_CONSTFUNC void reset_range(const size_type begin, const size_type end)
	{
		if PLF_CONSTEXPR (hardened)
		{
			check_index_is_within_size(begin);
			check_index_is_within_size(end);
		}

		if (begin == end)
		#ifdef PLF_CPP20_SUPPORT
			[[unlikely]]
		#endif
		{
			return;
		}

		const size_type begin_type_index = begin / PLF_TYPE_BITWIDTH, end_type_index = (end - 1) / PLF_TYPE_BITWIDTH, begin_subindex = begin % PLF_TYPE_BITWIDTH, distance_to_end_storage = (PLF_TYPE_BITWIDTH - (end % PLF_TYPE_BITWIDTH)) % PLF_TYPE_BITWIDTH;

		if (begin_type_index != end_type_index)
		{
			buffer[begin_type_index] &= ~(std::numeric_limits<storage_type>::max() << begin_subindex);

			#ifdef PLF_CPP20_SUPPORT
				if PLF_CONSTEVAL
				{
					std::fill_n(buffer + begin_type_index + 1, (end_type_index - 1) - begin_type_index, 0);
				}
				else
			#endif
			{
				std::memset(buffer + begin_type_index + 1, 0, ((end_type_index - 1) - begin_type_index) * sizeof(storage_type));
			}

			buffer[end_type_index] &= ~(std::numeric_limits<storage_type>::max() >> distance_to_end_storage);
		}
		else
		{
			buffer[begin_type_index] &= ~((std::numeric_limits<storage_type>::max() << begin_subindex) & (std::numeric_limits<storage_type>::max() >> distance_to_end_storage));
		}
	}



	PLF_CONSTFUNC void flip() PLF_NOEXCEPT
	{
		for (size_type current = 0, end = PLF_ARRAY_CAPACITY; current != end; ++current) buffer[current] = ~buffer[current];
		set_overflow_to_zero();
	}



	PLF_CONSTFUNC void flip(const size_type index)
	{
		if PLF_CONSTEXPR (hardened) check_index_is_within_size(index);

		buffer[index / PLF_TYPE_BITWIDTH] ^= storage_type(1) << (index % PLF_TYPE_BITWIDTH);
	}



	PLF_CONSTFUNC bool all() const PLF_NOEXCEPT
	{
		for (size_type current = 0, end = PLF_ARRAY_CAPACITY - 1; current != end; ++current)
		{
			if (buffer[current] != std::numeric_limits<storage_type>::max()) return false;
		}

		return last_word_with_overflow_set() == std::numeric_limits<storage_type>::max();
	}



	PLF_CONSTFUNC bool all_range(const size_type begin, const size_type end) const
	{
		if PLF_CONSTEXPR (hardened)
		{
			check_index_is_within_size(begin);
			check_index_is_within_size(end);
		}

		if (begin == end)
		#ifdef PLF_CPP20_SUPPORT
			[[unlikely]]
		#endif
		{
			return false;
		}

		const size_type begin_type_index = begin / PLF_TYPE_BITWIDTH, end_type_index = (end - 1) / PLF_TYPE_BITWIDTH, begin_subindex = begin % PLF_TYPE_BITWIDTH, distance_to_end_storage = (PLF_TYPE_BITWIDTH - (end % PLF_TYPE_BITWIDTH)) % PLF_TYPE_BITWIDTH;

		if (begin_type_index != end_type_index) // ie. if first and last bit to be set are not in the same storage_type unit
		{
			// Check first storage_type:
			if (static_cast<storage_type>(buffer[begin_type_index] | ~(std::numeric_limits<storage_type>::max() << begin_subindex)) != std::numeric_limits<storage_type>::max())
			{
				return false;
			}

			// Check all intermediate storage_type's (if any):
			for (size_type current = begin_type_index + 1; current != end_type_index; ++current)
			{
				if (buffer[current] != std::numeric_limits<storage_type>::max())
				{
					return false;
				}
			}

			// Write last storage_type:
			if (static_cast<storage_type>(buffer[end_type_index] | ~(std::numeric_limits<storage_type>::max() >> distance_to_end_storage)) != std::numeric_limits<storage_type>::max())
			{
				return false;
			}
		}
		else
		{
			if (static_cast<storage_type>(buffer[begin_type_index] | ~((std::numeric_limits<storage_type>::max() << begin_subindex) & (std::numeric_limits<storage_type>::max() >> distance_to_end_storage))) != std::numeric_limits<storage_type>::max())
			{
				return false;
			}
		}

		return true;
	}



	PLF_CONSTFUNC bool any() const PLF_NOEXCEPT
	{
		for (size_type current = 0, end = PLF_ARRAY_CAPACITY; current != end; ++current)
		{
			if (buffer[current] != 0) return true;
		}

		return false;
	}



	PLF_CONSTFUNC bool any_range(const size_type begin, const size_type end) const
	{
		if PLF_CONSTEXPR (hardened)
		{
			check_index_is_within_size(begin);
			check_index_is_within_size(end);
		}

		if (begin == end)
		#ifdef PLF_CPP20_SUPPORT
			[[unlikely]]
		#endif
		{
			return false;
		}

		const size_type begin_type_index = begin / PLF_TYPE_BITWIDTH, end_type_index = (end - 1) / PLF_TYPE_BITWIDTH, begin_subindex = begin % PLF_TYPE_BITWIDTH, distance_to_end_storage = (PLF_TYPE_BITWIDTH - (end % PLF_TYPE_BITWIDTH)) % PLF_TYPE_BITWIDTH;

		if (begin_type_index != end_type_index)
		{
			if ((buffer[begin_type_index] & (std::numeric_limits<storage_type>::max() << begin_subindex)) != 0) return true;

			for (size_type current = begin_type_index + 1; current != end_type_index; ++current)
			{
				if (buffer[current] != 0) return true;
			}

			if ((buffer[end_type_index] & (std::numeric_limits<storage_type>::max() >> distance_to_end_storage)) != 0) return true;
		}
		else
		{
			if ((buffer[begin_type_index] & ((std::numeric_limits<storage_type>::max() << begin_subindex) & (std::numeric_limits<storage_type>::max() >> distance_to_end_storage))) != 0) return true;
		}

		return false;
	}



	PLF_CONSTFUNC bool none() const PLF_NOEXCEPT
	{
		return !any();
	}



	PLF_CONSTFUNC bool none_range(const size_type begin, const size_type end) const
	{
		return !any_range(begin, end);
	}



	PLF_CONSTFUNC size_type count() const PLF_NOEXCEPT
	{
		size_type total = 0;

		for (size_type current = 0, end = PLF_ARRAY_CAPACITY; current != end; ++current)
		{
			total += plf::popcount(buffer[current]);
		}

		return total;
	}



	PLF_CONSTFUNC size_type count_range(const size_type begin, const size_type end) const
	{
		if PLF_CONSTEXPR (hardened)
		{
			check_index_is_within_size(begin);
			check_index_is_within_size(end);
		}

		if (begin == end)
		#ifdef PLF_CPP20_SUPPORT
			[[unlikely]]
		#endif
		{
			return 0;
		}

		const size_type begin_type_index = begin / PLF_TYPE_BITWIDTH, end_type_index = (end - 1) / PLF_TYPE_BITWIDTH, begin_subindex = begin % PLF_TYPE_BITWIDTH, distance_to_end_storage = (PLF_TYPE_BITWIDTH - (end % PLF_TYPE_BITWIDTH)) % PLF_TYPE_BITWIDTH;
		size_type total = 0;

		if (begin_type_index != end_type_index) // ie. if first and last bit to be set are not in the same storage_type unit
		{
			// Count first storage_type:
			total = plf::popcount(static_cast<storage_type>(buffer[begin_type_index] & (std::numeric_limits<storage_type>::max() << begin_subindex)));

			// Count all intermediate storage_type's (if any):
			for (size_type current = begin_type_index + 1; current != end_type_index; ++current)
			{
				total += plf::popcount(buffer[current]);
			}

			// Count last storage_type:
			total += plf::popcount(static_cast<storage_type>(buffer[end_type_index] & (std::numeric_limits<storage_type>::max() >> distance_to_end_storage)));
			return total;
		}
		else
		{
			return plf::popcount(static_cast<storage_type>(buffer[begin_type_index] & ((std::numeric_limits<storage_type>::max() << begin_subindex) & (std::numeric_limits<storage_type>::max() >> distance_to_end_storage))));
		}
	}



private:

	PLF_CONSTFUNC size_type search_one_forwards(size_type word_index) const PLF_NOEXCEPT
	{
		const size_type end = PLF_ARRAY_CAPACITY;

		do
		{
			if (buffer[word_index] != 0) return (word_index * PLF_TYPE_BITWIDTH) + plf::countr_zero(buffer[word_index]);
		} while (++word_index != end);

		return std::numeric_limits<size_type>::max();
	}



	PLF_CONSTFUNC size_type search_one_backwards(size_type word_index) const PLF_NOEXCEPT
	{
		do
		{
			if (buffer[word_index] != 0) return (((word_index + 1) * PLF_TYPE_BITWIDTH) - plf::countl_zero(buffer[word_index])) - 1;
		} while (word_index-- != 0);

		return std::numeric_limits<size_type>::max();
	}



	PLF_CONSTFUNC size_type search_zero_forwards(size_type word_index) const PLF_NOEXCEPT
	{ // The unused bits in the final storage_type are always 0, so it is checked with them set to 1 instead
		for (const size_type last = PLF_ARRAY_CAPACITY - 1; word_index != last; ++word_index)
		{
			if (buffer[word_index] != std::numeric_limits<storage_type>::max()) return (word_index * PLF_TYPE_BITWIDTH) + plf::countr_one(buffer[word_index]);
		}

		const storage_type last_word = last_word_with_overflow_set();
		return (last_word != std::numeric_limits<storage_type>::max()) ? (word_index * PLF_TYPE_BITWIDTH) + plf::countr_one(last_word) : std::numeric_limits<size_type>::max();
	}



	PLF_CONSTFUNC size_type search_zero_backwards(size_type word_index) const PLF_NOEXCEPT
	{
		do
		{
			if (buffer[word_index] != std::numeric_limits<storage_type>::max()) return (((word_index + 1) * PLF_TYPE_BITWIDTH) - plf::countl_one(buffer[word_index])) - 1;
		} while (word_index-- != 0);

		return std::numeric_limits<size_type>::max();;
	}



public:

	PLF_CONSTFUNC size_type first_one() const PLF_NOEXCEPT
	{
		return search_one_forwards(0);
	}



	PLF_CONSTFUNC size_type next_one(size_type index) const // note: we are searching from current position, not current position + 1
	{
		if PLF_CONSTEXPR (hardened) check_index_is_within_size(index);

		// Search within current buffer word:
		size_type word_index = index / PLF_TYPE_BITWIDTH;
		index %= PLF_TYPE_BITWIDTH;
		const storage_type current_word = buffer[word_index] >> index;

		if (current_word != 0) return (word_index * PLF_TYPE_BITWIDTH) + plf::countr_zero(current_word) + index;
		if (++word_index == PLF_ARRAY_CAPACITY) return std::numeric_limits<size_type>::max();
		return search_one_forwards(word_index);
	}



	PLF_CONSTFUNC size_type last_one() const PLF_NOEXCEPT
	{
		return search_one_backwards(PLF_ARRAY_CAPACITY - 1);
	}



	PLF_CONSTFUNC size_type prev_one(size_type index) const
	{
		if PLF_CONSTEXPR (hardened) check_index_is_within_size(index);

		size_type word_index = index / PLF_TYPE_BITWIDTH;
		index %= PLF_TYPE_BITWIDTH;

		const storage_type current_word = buffer[word_index] << ((PLF_TYPE_BITWIDTH - 1) - index);

		if (current_word != 0) return ((word_index * PLF_TYPE_BITWIDTH) + index) - plf::countl_zero(current_word);
		if (word_index == 0) return std::numeric_limits<size_type>::max();
		return search_one_backwards(word_index - 1);
	}



	PLF_CONSTFUNC size_type first_zero() const PLF_NOEXCEPT
	{
		return search_zero_forwards(0);
	}



	PLF_CONSTFUNC size_type next_zero(size_type index) const // note: we are searching from current position, not current position + 1
	{
		if PLF_CONSTEXPR (hardened) check_index_is_within_size(index);

		// Search within current buffer word:
		size_type word_index = index / PLF_TYPE_BITWIDTH;
		index %= PLF_TYPE_BITWIDTH;
		const storage_type current_word = buffer[word_index] | ~(std::numeric_limits<storage_type>::max() << index); // Set leading bits up-to-and-including the supplied index to 1

		if (current_word != std::numeric_limits<storage_type>::max())
		{
			index = (word_index * PLF_TYPE_BITWIDTH) + plf::countr_one(current_word);
			return (index < total_size) ? index : std::numeric_limits<size_type>::max(); // The unused bits in the final storage_type are always 0, so a zero found there is not in the bitset
		}

		if (++word_index == PLF_ARRAY_CAPACITY) return std::numeric_limits<size_type>::max();

		return search_zero_forwards(word_index);
	}



	PLF_CONSTFUNC size_type last_zero() const PLF_NOEXCEPT
	{
		const storage_type last_word = last_word_with_overflow_set();

		if (last_word != std::numeric_limits<storage_type>::max()) return ((PLF_ARRAY_CAPACITY * PLF_TYPE_BITWIDTH) - plf::countl_one(last_word)) - 1;
		if (PLF_ARRAY_CAPACITY == 1) return std::numeric_limits<size_type>::max();

		return search_zero_backwards(PLF_ARRAY_CAPACITY - 2);
	}



	PLF_CONSTFUNC size_type prev_zero(size_type index) const
	{
		if PLF_CONSTEXPR (hardened) check_index_is_within_size(index);

		size_type word_index = index / PLF_TYPE_BITWIDTH;
		index %= PLF_TYPE_BITWIDTH;

		const storage_type current_word = buffer[word_index] | ~(std::numeric_limits<storage_type>::max() >> ((PLF_TYPE_BITWIDTH - 1) - index));

		if (current_word != std::numeric_limits<storage_type>::max())
		{
			return (((word_index + 1) * PLF_TYPE_BITWIDTH) - plf::countl_one(current_word)) - 1;
		}

		if (word_index == 0) return std::numeric_limits<size_type>::max();

		return search_zero_backwards(word_index - 1);
	}



	PLF_CONSTFUNC void operator = (const bitsetb &source)
	{
		check_source_size(source.total_size);
		std::copy(source.buffer, source.buffer + PLF_ARRAY_CAPACITY_CALC((source.total_size < total_size) ? source.total_size : total_size), buffer);
	}



	#ifdef PLF_MOVE_SEMANTICS_SUPPORT
		PLF_CONSTFUNC void operator = (bitsetb &&source) PLF_NOEXCEPT
		{
			assert(source.buffer != NULL);
			assert(&source != this);

			if PLF_CONSTEXPR (!user_supplied_buffer)
			{
				PLF_DEALLOCATE(allocator_type, *this, buffer, PLF_ARRAY_CAPACITY);
			}

			buffer = source.buffer;
			total_size = source.total_size;
			source.buffer = NULL;
			source.total_size = 0;
		}
	#endif



 	PLF_CONSTFUNC bool operator == (const bitsetb &source) const PLF_NOEXCEPT
	{
 		return (source.total_size == total_size) && std::equal(source.buffer, source.buffer + PLF_ARRAY_CAPACITY, buffer);
	}



 	PLF_CONSTFUNC bool operator != (const bitsetb &source) const PLF_NOEXCEPT
	{
		return !(*this == source);
	}



	PLF_CONSTFUNC size_type size() const PLF_NOEXCEPT
 	{
 		return total_size;
 	}



	PLF_CONSTFUNC size_type memory() const PLF_NOEXCEPT
 	{
		 return sizeof(*this) + PLF_ARRAY_CAPACITY_BYTES;
 	}



	PLF_CONSTFUNC void change_size(const size_type new_size)
 	{
		if PLF_CONSTEXPR (!user_supplied_buffer)
		{
			const size_type new_word_size = PLF_ARRAY_CAPACITY_CALC(new_size);
			storage_type *new_buffer = PLF_ALLOCATE(allocator_type, *this, new_word_size, buffer);
			std::uninitialized_copy(buffer, buffer + PLF_ARRAY_CAPACITY_CALC((new_size > total_size) ? total_size : new_size), new_buffer);

			if (new_size > total_size)
			{
				const size_type current_word_size = PLF_ARRAY_CAPACITY_CALC(total_size);
				std::uninitialized_copy(buffer, buffer + current_word_size, new_buffer);

				#ifdef PLF_CPP20_SUPPORT
					if PLF_CONSTEVAL
					{
						std::fill_n(new_buffer + current_word_size, new_word_size - current_word_size, 0);
					}
					else
				#endif
				{
					std::memset(new_buffer + current_word_size, 0, (new_word_size - current_word_size) * sizeof(storage_type));
				}
			}

			PLF_DEALLOCATE(allocator_type, *this, buffer, PLF_ARRAY_CAPACITY);
			buffer = new_buffer;
		}

		total_size = new_size;
		if (new_size > total_size) reset_range(total_size, new_size);

		if (total_size != 0) set_overflow_to_zero(); // Only once total_size is the new size: with the old size this wrote past the end of a smaller new buffer, and left the bits past the new size set
 	}


private:

	PLF_CONSTFUNC void check_source_size(const size_type source_size) const
	{
		if (source_size < total_size)
		{
			#ifdef PLF_EXCEPTIONS_SUPPORT
				throw std::length_error("Source smaller than *this, cannot interprocess.");
			#else
				std::terminate();
			#endif
		}
	}



public:

	PLF_CONSTFUNC bitsetb & operator &= (const bitsetb& source)
	{
		check_source_size(source.total_size);
		for (size_type current = 0, end = PLF_ARRAY_CAPACITY; current != end; ++current) buffer[current] &= source.buffer[current];
		return *this;
	}



	PLF_CONSTFUNC bitsetb<false, storage_type, allocator_type, hardened> operator & (const bitsetb& source) const
	{
		check_source_size(source.total_size);
		plf::bitsetb<false, storage_type, allocator_type, hardened> result(total_size);
		for (size_type current = 0, end = PLF_ARRAY_CAPACITY; current != end; ++current) result.buffer[current] = buffer[current] & source.buffer[current];
		return result;
	}



	PLF_CONSTFUNC bitsetb & operator |= (const bitsetb& source)
	{
		check_source_size(source.total_size);
		for (size_type current = 0, end = PLF_ARRAY_CAPACITY; current != end; ++current) buffer[current] |= source.buffer[current];
		return *this;
	}



	PLF_CONSTFUNC bitsetb<false, storage_type, allocator_type, hardened> operator | (const bitsetb& source) const
	{
		check_source_size(source.total_size);
		bitsetb<false, storage_type, allocator_type, hardened> result(total_size);
		for (size_type current = 0, end = PLF_ARRAY_CAPACITY; current != end; ++current) result.buffer[current] = buffer[current] | source.buffer[current];
		return result;
	}



	PLF_CONSTFUNC bitsetb & operator ^= (const bitsetb& source)
	{
		check_source_size(source.total_size);
		for (size_type current = 0, end = PLF_ARRAY_CAPACITY; current != end; ++current) buffer[current] ^= source.buffer[current];
		return *this;
	}



	PLF_CONSTFUNC bitsetb<false, storage_type, allocator_type, hardened> operator ^ (const bitsetb& source) const
	{
		check_source_size(source.total_size);
		bitsetb<false, storage_type, allocator_type, hardened> result(total_size);
		for (size_type current = 0, end = PLF_ARRAY_CAPACITY; current != end; ++current) result.buffer[current] = buffer[current] ^ source.buffer[current];
		return result;
	}



	PLF_CONSTFUNC bitsetb operator ~ () const
	{
		bitsetb<false, storage_type, allocator_type, hardened> result(*this);
		result.flip();
		return result;
	}



	PLF_CONSTFUNC bitsetb & operator >>= (size_type shift_amount) PLF_NOEXCEPT
	{
		size_type end = PLF_ARRAY_CAPACITY - 1;

		if (shift_amount >= PLF_TYPE_BITWIDTH)
		{
			size_type current = 0;

			if (shift_amount < total_size)
			#ifdef PLF_CPP20_SUPPORT
				[[likely]]
			#endif
			{
				size_type current_source = shift_amount / PLF_TYPE_BITWIDTH;

				if ((shift_amount %= PLF_TYPE_BITWIDTH) != 0)
				{
					const storage_type shifter = PLF_TYPE_BITWIDTH - shift_amount;

					for (; current_source != end; ++current, ++current_source)
					{
						buffer[current] = (buffer[current_source] >> shift_amount) | (buffer[current_source + 1] << shifter);
					}

					buffer[current++] = buffer[end] >> shift_amount;
				}
				else
				{
					++end;

					for (; current_source != end; ++current, ++current_source)
					{
						buffer[current] = buffer[current_source];
					}
				}
			}

			#ifdef PLF_CPP20_SUPPORT
				if PLF_CONSTEVAL
				{
					std::fill_n(buffer + current, PLF_ARRAY_CAPACITY - current, 0);
				}
				else
			#endif
			{
				std::memset(buffer + current, 0, (PLF_ARRAY_CAPACITY - current) * sizeof(storage_type));
			}
		}
		else if (shift_amount != 0)
		{
			const storage_type shifter = PLF_TYPE_BITWIDTH - shift_amount;

			for (size_type current = 0; current != end; ++current)
			{
				buffer[current] = (buffer[current] >> shift_amount) | (buffer[current + 1] << shifter);
			}

			buffer[end] >>= shift_amount;
		}

		return *this;
	}



	// >>= but from a given index onwards only
	PLF_CONSTFUNC void shift_left_range (size_type shift_amount, const size_type first)
	{
		assert(first < total_size);

		size_type end = PLF_ARRAY_CAPACITY - 1;
		const size_type first_word_index = first / PLF_TYPE_BITWIDTH;
		const storage_type first_word = buffer[first_word_index];

		if (shift_amount >= PLF_TYPE_BITWIDTH)
		{
			size_type current = first_word_index;

			if (shift_amount < total_size - first)
			#ifdef PLF_CPP20_SUPPORT
				[[likely]]
			#endif
			{
				size_type current_source = first_word_index + (shift_amount / PLF_TYPE_BITWIDTH);

				if ((shift_amount %= PLF_TYPE_BITWIDTH) != 0)
				{
					const storage_type shifter = static_cast<storage_type>(PLF_TYPE_BITWIDTH - shift_amount);

					for (; current_source != end; ++current, ++current_source)
					{
						buffer[current] = (buffer[current_source] >> shift_amount) | (buffer[current_source + 1] << shifter);
					}

					buffer[current++] = buffer[end] >> shift_amount;
				}
				else
				{
					++end;

					for (; current_source != end; ++current, ++current_source)
					{
						buffer[current] = buffer[current_source];
					}
				}
			}

			#ifdef PLF_CPP20_SUPPORT
				if PLF_CONSTEVAL
				{
					std::fill_n(buffer + current, PLF_ARRAY_CAPACITY - current, 0);
				}
				else
			#endif
			{
				std::memset(buffer + current, 0, (PLF_ARRAY_CAPACITY - current) * sizeof(storage_type));
			}
		}
		else if (shift_amount != 0)
		{
			const storage_type shifter = static_cast<storage_type>(PLF_TYPE_BITWIDTH - shift_amount);

			for (size_type current = first_word_index; current != end; ++current)
			{
				buffer[current] = (buffer[current] >> shift_amount) | (buffer[current + 1] << shifter);
			}

			buffer[end] >>= shift_amount;
		}

		// Restore X bits to first word
		const storage_type remainder = static_cast<storage_type>(first - (first_word_index * PLF_TYPE_BITWIDTH));
  		buffer[first_word_index] = (buffer[first_word_index] & (std::numeric_limits<storage_type>::max() << remainder)) | (first_word & (std::numeric_limits<storage_type>::max() >> (PLF_TYPE_BITWIDTH - remainder)));
	}



	// An optimization of the above for shifting by 1:
	PLF_CONSTFUNC void shift_left_range_one (const size_type first)
	{
		assert(first < total_size);

		const size_type end = PLF_ARRAY_CAPACITY - 1, first_word_index = first / PLF_TYPE_BITWIDTH;
		const storage_type first_word = buffer[first_word_index], shifter = PLF_TYPE_BITWIDTH - 1;

		for (size_type current = first_word_index; current != end; ++current)
		{
			buffer[current] = (buffer[current] >> 1) | (buffer[current + 1] << shifter);
		}

		buffer[end] >>= 1;

		// Restore X bits to first word
		const storage_type remainder = static_cast<storage_type>(first - (first_word_index * PLF_TYPE_BITWIDTH));
  		buffer[first_word_index] = (buffer[first_word_index] & (std::numeric_limits<storage_type>::max() << remainder)) | (first_word & (std::numeric_limits<storage_type>::max() >> (PLF_TYPE_BITWIDTH - remainder)));
	}



	PLF_CONSTFUNC bitsetb & operator <<= (size_type shift_amount) PLF_NOEXCEPT
	{
		size_type current = PLF_ARRAY_CAPACITY;

		if (shift_amount < total_size)
		#ifdef PLF_CPP20_SUPPORT
			[[likely]]
		#endif
		{
			size_type current_source = PLF_ARRAY_CAPACITY - (shift_amount / PLF_TYPE_BITWIDTH);

			if ((shift_amount %= PLF_TYPE_BITWIDTH) != 0)
			{
				const storage_type shifter = PLF_TYPE_BITWIDTH - shift_amount;

				while (--current_source != 0)
				{
					buffer[--current] = (buffer[current_source - 1] >> shifter) | (buffer[current_source] << shift_amount);
				}

				buffer[--current] = buffer[current_source] << shift_amount;
			}
			else
			{
				do
				{
					buffer[--current] = buffer[--current_source];
				} while (current_source != 0);
			}
		}

		#ifdef PLF_CPP20_SUPPORT
			if PLF_CONSTEVAL
			{
				std::fill_n(buffer, current, 0);
			}
			else
		#endif
		{
			std::memset(buffer, 0, current * sizeof(storage_type));
		}

		set_overflow_to_zero();
		return *this;
	}



	#ifdef PLF_CPP11_SUPPORT
		template <class char_type = char, class traits = std::char_traits<char_type>, class string_allocator_type = std::allocator<char_type> >
		PLF_CONSTFUNC std::basic_string<char_type, traits, string_allocator_type> to_string(const char_type zero = char_type('0'), char_type one = char_type('1')) const
		{
			std::basic_string<char_type, traits, string_allocator_type> temp(total_size, zero);
	#else
		std::basic_string<char> to_string(const char zero = char('0'), char one = char('1')) const
		{
			typedef char char_type;
			std::basic_string<char> temp(total_size, zero);
	#endif
		#ifdef PLF_64BIT_SUPPORT
			if PLF_CONSTEXPR_NOT_CONSTEVAL(sizeof(zero) == 1)
			{
				bits_to_chars<true, storage_type>(buffer, &temp[0], zero, one, total_size);
				return temp;
			}
		#endif

		one -= zero;

		for (size_type index = 0, end = PLF_ARRAY_CAPACITY; index != end; ++index)
		{
 			if (buffer[index] != 0)
 			{
 				const size_type string_index = index * PLF_TYPE_BITWIDTH;
 				const storage_type value = buffer[index];

				for (storage_type subindex = 0, sub_end = PLF_TYPE_BITWIDTH; subindex != sub_end && (string_index + subindex) != total_size; ++subindex)
				{
					temp[total_size - (string_index + subindex + 1)] = zero + static_cast<char_type>(((value >> subindex) & storage_type(1)) * one);
				}
			}
		}

		return temp;
	}




	#ifdef PLF_CPP11_SUPPORT
		template <class char_type = char, class traits = std::char_traits<char_type>, class string_allocator_type = std::allocator<char_type> >
		PLF_CONSTFUNC std::basic_string<char_type, traits, string_allocator_type> to_rstring(const char_type zero = char_type('0'), char_type one = char_type('1')) const
		{
			std::basic_string<char_type, traits, string_allocator_type> temp(total_size, zero);
	#else
		std::basic_string<char> to_rstring(const char zero = char('0'), char one = char('1')) const
		{
			typedef char char_type;
			std::basic_string<char> temp(total_size, zero);
	#endif
		#ifdef PLF_64BIT_SUPPORT
			if PLF_CONSTEXPR_NOT_CONSTEVAL(sizeof(zero) == 1)
			{
				bits_to_chars<false, storage_type>(buffer, &temp[0], zero, one, total_size);
				return temp;
			}
		#endif

		one -= zero;

		for (size_type index = 0, end = PLF_ARRAY_CAPACITY; index != end; ++index)
		{
 			if (buffer[index] != 0)
 			{
 				const size_type string_index = index * PLF_TYPE_BITWIDTH;
 				const storage_type value = buffer[index];

				for (storage_type subindex = 0, sub_end = PLF_TYPE_BITWIDTH; subindex != sub_end && (string_index + subindex) != total_size; ++subindex)
				{
					temp[string_index + subindex] = zero + static_cast<char_type>(((value >> subindex) & storage_type(1)) * one);
				}
			}
		}

		return temp;
	}



private:

	template <typename number_type>
	PLF_CONSTFUNC void check_bitset_representable() const
	{
		if (total_size > static_cast<size_type>(std::log10(static_cast<double>(std::numeric_limits<number_type>::max()))) + 1)
		{
			#ifdef PLF_EXCEPTIONS_SUPPORT
				throw std::overflow_error("Bitset cannot be represented by this type due to the size of the bitset");
			#else
				std::terminate();
			#endif
		}
	}


	template <typename number_type>
	PLF_CONSTFUNC number_type to_type() const
	{
		check_bitset_representable<number_type>();
		number_type value = 0;

		for (size_type index = 0, multiplier = 1; index != total_size; ++index, multiplier *= 10)
		{
			value += operator [](index) * multiplier;
		}

		return value;
	}



	template <typename number_type>
	PLF_CONSTFUNC number_type to_reverse_type() const
	{
		check_bitset_representable<number_type>();
		number_type value = 0;

		for (size_type reverse_index = total_size, multiplier = 1; reverse_index != 0; multiplier *= 10)
		{
			value += operator [](--reverse_index) * multiplier;
		}

		return value;
	}


public:

	PLF_CONSTFUNC unsigned long to_ulong() const
	{
		return to_type<unsigned long>();
	}



	PLF_CONSTFUNC unsigned long to_rulong() const
	{
		return to_reverse_type<unsigned long>();
	}



	#ifdef PLF_CPP11_SUPPORT
		PLF_CONSTFUNC unsigned long long to_ullong() const
		{
			return to_type<unsigned long long>();
		}



		PLF_CONSTFUNC unsigned long long to_rullong() const
		{
			return to_reverse_type<unsigned long long>();
		}
	#endif



	PLF_CONSTFUNC void swap(bitsetb &source)
	{
		if (source.total_size != total_size)
		{
			#ifdef PLF_EXCEPTIONS_SUPPORT
				throw std::length_error("Bitsetb's do not have the same size, cannot swap.");
			#else
				std::terminate();
			#endif
		}

		for (size_type current = 0, end = PLF_ARRAY_CAPACITY; current != end; ++current) std::swap(buffer[current], source.buffer[current]);
	}

};


typedef bitsetb<false> bitsetc;


} // plf namespace


namespace std
{

	template <bool user_supplied, typename storage_type, class alloc, bool hardened>
	void swap (plf::bitsetb<user_supplied, storage_type, alloc, hardened> &a, plf::bitsetb<user_supplied, storage_type, alloc, hardened> &b)
	{
		a.swap(b);
	}



	template <bool user_supplied, typename storage_type, class alloc, bool hardened>
	ostream& operator << (ostream &os, const plf::bitsetb<user_supplied, storage_type, alloc, hardened> &bs)
	{
		return os << bs.to_string();
	}

}


#undef PLF_TYPE_BITWIDTH
#undef PLF_ARRAY_CAPACITY_CALC
#undef PLF_ARRAY_CAPACITY
#undef PLF_ARRAY_CAPACITY_BITS
#undef PLF_ARRAY_CAPACITY_BYTES


#ifdef PLF_BITSETB_DEFINES
	#include "plf_tools_undef.h"
#endif


#endif // PLF_BITSETB_H
