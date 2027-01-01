#ifndef AWEXM_UTIL_HPP
#define AWEXM_UTIL_HPP
#include <ctime>
#define _USE_MATH_DEFINES
#include <cmath>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <fstream>
#include <iostream>
#include <istream>
#include <string>
#include <stdexcept>
#include <type_traits>
#include <memory>
#include <unordered_map>
#include <utility>
#include <vector>

namespace AweXM {

using byte   = std::uint8_t;
using sbyte  = std::int8_t;
using word   = std::uint16_t;
using sword  = std::int16_t;
using dword  = std::uint32_t;
using sdword = std::int32_t;

using std::size_t;

using std::array;
using std::istream;
using std::make_shared;
using std::make_unique;
using std::ostream;
using std::pair;
using std::shared_ptr;
using std::string;
using std::unique_ptr;
using std::unordered_map;
using std::vector;

template<typename T>
struct is_collection {
	static constexpr bool value = false;
};
template<typename T>
struct is_collection<vector<T>> {
	static constexpr bool value = true;
};
template<typename T, std::size_t n>
struct is_collection<array<T, n>> {
	static constexpr bool value = true;
};

extern array<double(*)(size_t), 3> wave;

template<typename T, size_t n>
string arr2str(const array<T, n> &arr) {
	return { arr.begin(), std::find(arr.begin(), arr.end(), '\0') };
}

struct EnvPoint {
	word x, y;
	int idx;
};
double linterp(vector<EnvPoint> const&, double, double);

static constexpr char cursor_bottom_left[] = "\033[2J\033[999;1H";

void Rxy_volchg(word&, int);
string byte2hexstr(byte);
string note2str(byte);
string effect2str(byte, byte);
string volumecol2str(byte);
double note2period(int, int, bool);
double period2freq(double, bool);

// Tema 2: ierarhie exceptii
class exception : public std::runtime_error {
public:
	using std::runtime_error::runtime_error;
};

class parse_exception : public exception {
public:
	using exception::exception;
};

class decode_exception : public exception {
public:
	using exception::exception;
};

class audio_exception : public exception {
public:
	using exception::exception;
};

class gui_exception : public exception {
public:
	using exception::exception;
};

#define AWEXM_DRY_AVOIDER_DEF(oper, stream, C, before, after)                            \
template<typename T, typename = typename std::enable_if<!is_collection<T>::value>::type> \
void bin##oper(std::stream &s, T &dst, std::streamsize len = sizeof(T)) {                \
    before;                                                                              \
    s.oper(reinterpret_cast<C>(&dst), len);                                              \
    after;                                                                               \
}                                                                                        \
                                                                                         \
template<typename T, typename = typename std::enable_if<is_collection<T>::value>::type>  \
void bin##oper(std::stream &s, T &dst) {                                                 \
    for (auto &it : dst)                                                                 \
        bin##oper(s, it);                                                                \
}

AWEXM_DRY_AVOIDER_DEF(write, ostream, const char*
		,
		,
)
AWEXM_DRY_AVOIDER_DEF(read,  istream, char*
	, // inainte de s.oper(...)
	auto tell = s.tellg();

	, // dupa
	if (s.gcount() != len) {
		throw std::runtime_error("couldn't read " + std::to_string(len) + " bytes"
		                       + " at offset " + std::to_string(tell));
	}
)

}

#endif // AWEXM_UTIL_HPP
