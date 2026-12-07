#include "Effect.hpp"
#include "Pattern.hpp"
#include "Player.hpp"
#include "util.hpp"

namespace AweXM {

void Player::load(const Module &md) {
	*this = Player();
	m = &md;
	bpm = md.get_default_bpm();
	tempo = md.get_default_tempo();
	chst.clear();
	chst.resize(md.get_number_of_channels());
}

void Player::effmem_handle(ChannelState &out, int E, byte &xx, byte &x, byte &y) {
	constexpr char M[] = {'1', '2', '3', '9', 'A', 'H', 'P'}; // verificam xx      (byte)
	constexpr char N[] = {'4', '7', 'R'};                     // verificam x sau y (nibble)
	
	for (char c : M) {
		if (E == c) {
			if (xx) {
				out.memory[E][0] = x;
				out.memory[E][1] = y;
				out.memory[E][2] = xx;
			} else {
				x  = out.memory[E][0];
				y  = out.memory[E][1];
				xx = out.memory[E][2];
			}
		}
	}
	for (char c : N) {
		if (E == c) {
			if (x)      out.memory[E][0] = x;
			else   x  = out.memory[E][0];

			if (y)      out.memory[E][1] = y;
			else   y  = out.memory[E][1];

			if (x || y) out.memory[E][2] = xx;
			else   xx = out.memory[E][2]; 
		}
	}
}

void Player::process_cell_tick0_init(const Pattern::Cell &cell, ChannelState &out, bool portamento) {
	if (cell.instrument && !portamento)
		out.cell.instrument = cell.instrument;
	if (cell.note == 97)
		out.active = false;
	if (1 <= cell.note && cell.note <= 96) {
		out.cell.note = cell.note;

		if (!portamento) {
			out.vibrato_played =  false;
			out.sample         =  nullptr;
			out.loop_dir       = +1;
			out.sample_pos     =  0;
			out.p_temp         =  0;
	
			const auto &I = m->get_instruments();
			if (out.cell.instrument && out.cell.instrument <= I.size()) {
				const auto &S = I[out.cell.instrument - 1].get_samples();
				auto s_idx = I[out.cell.instrument - 1].get_sample_keymap_assignments()[cell.note - 1];

				if (s_idx >= S.size())
					s_idx = 0;

				out.sample  = &S[s_idx];
				out.volume  = out.sample->get_volume();
				out.panning = out.sample->get_panning();
				out.period  = note2period(
						cell.note - 1 + out.sample->get_relative_note_number(),
						out.sample->get_finetune(),
						m->get_linear());
			}
		}
	}
	if (cell.instrument && out.sample) {
		out.volume = out.sample->get_volume();
		out.panning = out.sample->get_panning();
		out.active = true;
	}
}

void Player::play(size_t framecnt, double rate, bool nice) {
	vector<vector<sword>> buf(framecnt);
	auto nc = m->get_number_of_channels();
	if ((nice_mode = nice)) {
		std::cerr << cursor_bottom_left;

		std::cout << nc << '\n';
		std::cout.flush();
	}
	for (auto &f : buf)
		f.resize(2 + nice * nc);
	for (;;) {
		render(buf, framecnt, rate);
		binwrite(std::cout, buf);
		std::cout.flush();
	}
}

void Player::render(vector<vector<sword>> &out, size_t framecnt, double rate) {
	for (size_t i = 0; i < framecnt; ++i, --frames_til_tick) {
		// un row contine mai multe tickuri si un tick mai multe frameuri stereo
		// cat de multe frameuri stereo incap intr-un tick?
		// (ca sa stim pentru ce valori ale lui i apelam advance())
		//
		// raspuns:
		// un tick dureaza 2.5/bpm secunde
		// un frame dureaza 1/rate secunde (din definitie)
		// cautam un n a.i. n*1/rate = 2.5/bpm
		// => n = 2.5*rate/bpm
		if (frames_til_tick <= 0.) {
			advance();
			frames_til_tick += 2.5 * rate / bpm;
		}
		double L = 0, R = 0;
		for (size_t j = 0; j < chst.size(); ++j) {
			auto &ch = chst[j];
			if (!ch.active || !ch.sample) {
				if (nice_mode && out[i].size() > 2)
					out[i][j + 2] = 0;
				continue;
			}
			if (ch.sample->get_data().empty()) {
				ch.active = false;
				if (nice_mode && out[i].size() > 2)
					out[i][j + 2] = 0;
				continue;
			}
			auto sample_end = ch.sample->get_sample_loop_start() + ch.sample->get_sample_loop_length();
			auto sample_pos = static_cast<size_t>(std::max(0., std::floor(ch.sample_pos)));
			sample_pos = std::min(sample_pos, ch.sample->get_data().size() - 1);


			// mixare
			double P = ch.panning / 256.;
			double O = ch.sample->get_data()[sample_pos] * (ch.volume / 64.);
			L += O * (global_volume / 64.) * std::sqrt(1. - P);
			R += O * (global_volume / 64.) * std::sqrt(P);
			if (nice_mode && out[i].size() > 2)
				out[i][j + 2] = static_cast<sword>(std::min(std::max(-32768L, std::lround(O)), 32767L));

			// avansare in sample in fct de viteza
			ch.sample_pos += ch.loop_dir * period2freq(ch.period + ch.p_temp , m->get_linear()) / rate;

			// looping
			switch (ch.sample->get_loop_type()) {
			case Sample::loop_type::FORWARD_LOOP:
				if (ch.sample_pos >= sample_end)
					ch.sample_pos = ch.sample->get_sample_loop_start();
				break;

			case Sample::loop_type::NO_LOOP:
				if (static_cast<size_t>(ch.sample_pos) >= ch.sample->get_data().size())
					ch.active = false;
				break;
			
			case Sample::loop_type::PING_PONG_LOOP:
				if (ch.loop_dir == -1 && ch.sample_pos <= ch.sample->get_sample_loop_start()) {
					ch.loop_dir *= -1;
					ch.sample_pos = ch.sample->get_sample_loop_start();
				}
				if (ch.sample_pos >= sample_end) {
					ch.loop_dir *= -1;
					ch.sample_pos = sample_end - 1;
				}
				break;
			}
		}
		double nc = m->get_number_of_channels();
		out[i][0] = static_cast<sword>(std::min(std::max(-32768L, std::lround(L / nc)), 32767L));
		out[i][1] = static_cast<sword>(std::min(std::max(-32768L, std::lround(R / nc)), 32767L));
	}
}

void Player::advance() {
	if (!m)
		return;

	const auto &pot = m->get_pattern_order_table();
	const auto &T = m->get_patterns()[pot[song_pos]].get_table();
	if (nice_mode && first_tick)
		std::cerr << " | ";
	for (size_t i = 0; i < chst.size(); ++i) {
		auto &state = chst[i];
		if (nice_mode && first_tick)
			std::cerr << state.cell << " | ";
		if (first_tick) {
			state.cell = T[row][i];
			state.cell.effect_type = T[row][i].effect_type;
			state.cell.effect_parameter = T[row][i].effect_parameter;
		}

		if (first_tick)
			process_cell_tick0_init(state.cell, state,
			   (state.cell.volume_column_byte & 0xF0) == 0xF0
			|| (state.cell.effect_type == 3)
			|| (state.cell.effect_type == 5));

		//
		// efecte #1 (vol)
		//
		byte V = state.cell.volume_column_byte, Vx = V & 0x0F;
		if (V >= 0x10 && V <= 0x50 && first_tick)
			Effects::SetVolume().do_tick0(*this, state.cell, state, V - 0x10, 0, 0);
		else switch (V & 0xF0) {
		case 0x60:
			/* (-x) Volume slide down */ {
				if (!first_tick)
					Effects::VolumeSlide().do_rest(*this, state.cell, state, 0, 0, Vx);
			}
			break;
		case 0x70:
			/* (+x) Volume slide up */ {
				if (!first_tick)
					Effects::VolumeSlide().do_rest(*this, state.cell, state, 0, Vx, 0);
			}
			break;
		case 0x80:
			/* (Dx) Fine volume slide down */ {
				if (first_tick)
					Effects::FineVolumeSlideDown().do_tick0(*this, state.cell, state, 0, 0xB, Vx);
			}
			break;
		case 0x90:
			/* (Ux) Fine volume slide up */ {
				if (first_tick)
					Effects::FineVolumeSlideUp().do_tick0(*this, state.cell, state, 0, 0xA, Vx);
			}
			break;
		case 0xA0:
			/* (Sx) Set vibrato speed */ {
				byte xx = Vx * 0x10, x = xx >> 4, y = xx & 0x0F;
				if (first_tick)
					effmem_handle(state, '4', xx, x, y);
			}
			break;
		case 0xB0:
			/* (Vx) Vibrato */
			if (!nice_mode)
				std::cerr << "Unimplemented Vx\n";
			break;
		case 0xC0:
			/* (Px) Set panning position */ {
				if (first_tick)
					Effects::SetPanning().do_tick0(*this, state.cell, state, Vx * 0x10, 0, 0);
			}
			break;
		case 0xD0:
			/* (Lx) Panning slide left */ {
				if (!first_tick)
					Effects::PanningSlide().do_rest(*this, state.cell, state, 0, 0, Vx);
			}
			break;
		case 0xE0:
			/* (Rx) Panning slide right */ {
				if (!first_tick)
					Effects::PanningSlide().do_rest(*this, state.cell, state, 0, Vx, 0);
			}
			break;
		case 0xF0:
			/* (Mx) Tone portamento */ {
				byte xx = Vx * 0x10, x = xx >> 4, y = xx & 0x0F;
				effmem_handle(state, '3', xx, x, y);
				if (first_tick)
					Effects::TonePortamento().do_tick0(*this, state.cell, state, xx, x, y);
				else Effects::TonePortamento().do_rest(*this, state.cell, state, xx, x, y);
			}
			break;
		}

		//
		// efecte #2 (normale)
		//
		char E = 0;
		if (state.cell.effect_type <= 0x09)
			E = static_cast<char>(state.cell.effect_type + '0');
		else if (state.cell.effect_type <= 0x21)
			E = static_cast<char>(state.cell.effect_type - 0xA + 'A');
		else if (!nice_mode)
			std::cerr << "warning: bad effect " << state.cell.effect_type << '\n';
		byte xx = state.cell.effect_parameter;
		byte x = xx >> 4, y = xx & 0x0F;
		effmem_handle(state, E, xx, x, y);
		auto eff = Effects::dispatch_eff(E, x);
		if (eff) {
			if (first_tick)
				eff.get()->do_tick0(*this, state.cell, state, xx, x, y);
			else eff.get()->do_rest(*this, state.cell, state, xx, x, y);
		} else if (!nice_mode)
			std::cerr << "Unimplemented effect " << (char)E << byte2hexstr(x)[1] << '\n';
	}
	if (nice_mode && first_tick)
		std::cerr << '\n';

	// from pollak.thebe.de/b/the-xm-format:
	first_tick = false;
	if (++tick >= tempo) {
		tick = 0;
		if (repeat_row > 0)
			--repeat_row;
		else {
			first_tick = true;
			if (++row >= T.size())
				pattern_break = true;
		}
		if (row_jump || pattern_break) {
			row = row_jump_target;
			row_jump_target = 0; // bug E6x
		}
		if (pattern_break) {
			if (nice_mode)
				std::cerr << cursor_bottom_left;
			song_pos = new_song_pos;
			if (song_pos >= m->get_song_length())
				song_pos = m->get_restart_position();
			new_song_pos = song_pos + 1;
			row_jump_target = 0;
		}
		if (row >= T.size()) row = 0; // bug play garbage
		row_jump = pattern_break = false;
	}
}

}
