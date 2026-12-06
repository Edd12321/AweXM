#ifndef AWEXM_LOGO_HPP
#define AWEXM_LOGO_HPP
#include <cstddef>

namespace AweXM {

unsigned char logo[] = {
	#include "logo_data.inc"
};
std::size_t logo_len = sizeof logo;

}
#endif // AWEXM_LOGO_HPP
