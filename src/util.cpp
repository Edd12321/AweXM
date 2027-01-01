#include "Player.hpp"
#include "util.hpp"

namespace AweXM {

array<double(*)(size_t), 3> wave = {
	[](size_t i) { return sin(2 * M_PI * static_cast<double>(i) / 64); },
	[](size_t i) { return 1 - static_cast<double>(((i + 32) % 64)) / 32.; },
	[](size_t i) { return i < 32 ? 1. : -1.; }
};

double linterp(vector<pair<sword, sword>> const &env, double T, double def) {
	if (env.empty()) return def;
	if (T <= env.front().first) return env.front().second;
	if (T >= env.back().first) return env.back().second;
	for (size_t i = 1; i < env.size(); ++i) {
		double x1 = env[i].first, y1 = env[i].second;
		if (T <= x1) {
			double x0 = env[i - 1].first, y0 = env[i - 1].second;
			return (y1 - y0) / (x1 - x0) * (T - x0) + y0;
		}
	}
	return def;
}

void Rxy_volchg(word &vol, int par) {
	byte xx = 0, x = 0, y = 0;
	Player::ChannelState dummy;
	Player::effmem_handle(dummy, 'R', xx, x, y);
	switch (par) {
	case 0x0: vol = x;         break;
	case 0x1: vol -= 1;        break;
	case 0x2: vol -= 2;        break;
	case 0x3: vol -= 4;        break;
	case 0x4: vol -= 8;        break;
	case 0x5: vol -= 16;       break;
	case 0x6: vol = (vol*2)/3; break;
	case 0x7: vol /= 2;        break;
	case 0x8: /* empty */      break;
	case 0x9: vol += 1;        break;
	case 0xA: vol += 2;        break;
	case 0xB: vol += 4;        break;
	case 0xC: vol += 8;        break;
	case 0xD: vol += 16;       break;
	case 0xE: vol = (vol*3)/2; break;
	case 0xF: vol *= 2;        break;
	}
	if (vol > 64) vol = 64;
}

string byte2hexstr(byte b) {
	constexpr char hex[] = "0123456789ABCDEF";
	string ret;
	ret += hex[b / 16];
	ret += hex[b % 16];
	return ret;
}
string note2str(byte note) {
	static const char names[][3] = {
		"C-", "C#", "D-", "D#", "E-", "F-",
		"F#", "G-", "G#", "A-", "A#", "B-"
	};
	if (note == 0)
		return "---";
	if (note == 97)
		return "OFF";
	if (note > 97)
		return "???";

	--note;
	return string(names[note % 12]) + std::to_string(note / 12);
}
string effect2str(byte effect_type, byte effect_parameter) {
	string ret;
	if (!effect_type && !effect_parameter)
		ret = "...";
	else {
		if (effect_type <= 0x09)
			ret += static_cast<char>(effect_type + '0');
		else if (effect_type <= 0x21)
			ret += static_cast<char>(effect_type - 0xA + 'A');
		else ret = "?";
		ret += byte2hexstr(effect_parameter);
	}
	return ret;
}

string volumecol2str(byte V) {
	if (!V)
		return "..";
	if (V >= 0x10 && V <= 0x50)
		return byte2hexstr(V);
	char c = '?';
	switch (V & 0xF0) {
	case 0x60: c = '-'; break;
	case 0x70: c = '+'; break;
	case 0x80: c = 'D'; break;
	case 0x90: c = 'U'; break;
	case 0xA0: c = 'S'; break;
	case 0xB0: c = 'V'; break;
	case 0xC0: c = 'P'; break;
	case 0xD0: c = 'L'; break;
	case 0xE0: c = 'R'; break;
	case 0xF0: c = 'M'; break;
	}
	return string(1, c) + byte2hexstr(V & 0x0F)[1];
}

double note2period(int note, int finetune, bool linear) {
	// all of this is from xm-form.txt
	static constexpr double period_tab[] = {
		907, 900, 894, 887, 881, 875, 868, 862, 856, 850, 844, 838, 832, 826, 820, 814,
		808, 802, 796, 791, 785, 779, 774, 768, 762, 757, 752, 746, 741, 736, 730, 725,
		720, 715, 709, 704, 699, 694, 689, 684, 678, 675, 670, 665, 660, 655, 651, 646,
		640, 636, 632, 628, 623, 619, 614, 610, 604, 601, 597, 592, 588, 584, 580, 575,
		570, 567, 563, 559, 555, 551, 547, 543, 538, 535, 532, 528, 524, 520, 516, 513,
		508, 505, 502, 498, 494, 491, 487, 484, 480, 477, 474, 470, 467, 463, 460, 457
	};
	auto ft = finetune / 16.;
	int ift = static_cast<int>(std::floor(ft));
	if (linear)
		return 7680. - note * 64. - finetune / 2.;

	// https://github.com/danielepiccone/xm_file/blob/main/xm.txt
	// versiunea din README are un bug
	return (period_tab[note % 12 * 8 + ift] * (1 - (ft - ift))
	      + period_tab[note % 12 * 8 + ift + 1] * (ft - ift))
	     * 16. / std::pow(2., note / 12);
}

double period2freq(double period, bool linear) {
	if (linear)
		return 8363. * std::pow(2., (4608 - period) / 768.);
	return 8363. * 1712. / period;
}

}
