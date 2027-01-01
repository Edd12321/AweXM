#include "Effect.hpp"
#include "Pattern.hpp"
#include "Player.hpp"
#include "util.hpp"

namespace AweXM {

//
// impl area
//
[[nodiscard]] byte Player::get_song_pos() const noexcept {
	return global_state.song_pos;
}
[[nodiscard]] word Player::get_row() const noexcept {
	return global_state.row;
}
[[nodiscard]] const Module *Player::get_module() const noexcept {
	return m;
}
//void Player::runeff(Effects::Effect &eff, Pattern::Cell &cell, size_t i, int xx, int x, int y) {
//	eff.run(global_state, cell, chst[i], xx, x, y); 
//}
void Player::runeff0(Effects::Effect &eff, Pattern::Cell &cell, size_t i, int xx, int x, int y) {
	eff.do_tick0(global_state, cell, chst[i], xx, x, y); 
}
//void Player::runeff_rest(Effects::Effect &eff, Pattern::Cell &cell, size_t i, int xx, int x, int y) {
//	eff.do_rest(global_state, cell, chst[i], xx, x, y); 
//}

void Player::load(const Module &md) {
	*this = Player();
	m = &md;
	global_state.bpm = md.get_default_bpm();
	global_state.tempo = md.get_default_tempo();
	global_state.linear = md.get_linear();
	chst.clear();
	chst.resize(md.get_number_of_channels());
}

void Player::effmem_handle(ChannelState &out, int E, byte &xx, byte &x, byte &y) {
	constexpr char M[] = {'1', '2', '3', '9', 'A', 'H', 'P', 'T'}; // verificam xx      (byte)
	constexpr char N[] = {'4', '7', 'R'};                          // verificam x sau y (nibble)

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
	out.txy_note_on = true;
	if (cell.instrument) {
		if (!portamento)
			out.cell.instrument = cell.instrument;
		out.rxy_counter = 0;
	}
	const auto &I = m->get_instruments();
	if (1 <= cell.note && cell.note <= 96) {
		out.v_fade = 65535;
		out.cell.note = cell.note;

		if (!portamento) {
			out.vibrato_played =  false;
			out.vibrato_idx    = 0;
			out.loop_dir       = +1;
			out.sample_pos     =  0;
	
			if (out.cell.instrument && out.cell.instrument <= I.size()) {
				const auto &S = I[out.cell.instrument - 1].get_samples();
				auto s_idx = I[out.cell.instrument - 1].get_sample_keymap_assignments()[cell.note - 1];

				if (s_idx >= S.size())
					s_idx = 0;

				out.inst    = &I[out.cell.instrument - 1];
				out.sample  = &S[s_idx];
				out.volume  = out.sample->get_volume();
				out.panning = out.sample->get_panning();
				out.period  = note2period(
						cell.note - 1 + out.sample->get_relative_note_number(),
						out.sample->get_finetune(),
						global_state.linear);
				
				out.Penv_tick = out.Venv_tick = 0;
				out.key_off = false;
			}
		}
		if (out.sample)
			out.active = true;
	} else if (cell.note == 97) {
		if (out.cell.instrument && out.cell.instrument <= I.size()) {
			out.v_fade = 65534;
			out.faderate = I[out.cell.instrument - 1].get_volume_fadeout();
			out.key_off = true;
		} else out.active = false;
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
			frames_til_tick += 2.5 * rate / global_state.bpm;
		}
		double L = 0, R = 0;
		for (size_t j = 0; j < chst.size(); ++j) {
			auto &ch = chst[j];
			if (!ch.active || !ch.sample || ch.sample->get_data().empty()) {
				if (out[i].size() > 2)
					out[i][j + 2] = 0;
				continue;
			}
			auto loop_start = ch.sample->get_sample_loop_start();
			auto loop_end   = ch.sample->get_sample_loop_length();
			auto loop_type  = ch.sample->get_loop_type();
			auto sample_end = loop_start + loop_end;
			const auto &sample = ch.sample->get_data();

			// looping
			switch (loop_type) {
			case Sample::loop_type::FORWARD_LOOP:
				if (ch.sample_pos >= sample_end)
					ch.sample_pos = loop_start;
				break;

			case Sample::loop_type::NO_LOOP:
				if (static_cast<size_t>(ch.sample_pos) >= sample.size())
					ch.active = false;
				break;
			
			case Sample::loop_type::PING_PONG_LOOP:
				if (ch.loop_dir == -1 && ch.sample_pos <= loop_start) {
					ch.loop_dir *= -1;
					ch.sample_pos = loop_start;
				}
				if (ch.sample_pos >= sample_end) {
					ch.loop_dir *= -1;
					ch.sample_pos = sample_end - 1;
				}
				break;
			}

			// mixare
			double P = ch.panning;
			double O = 0;
			if (ch.txy_note_on && ch.active
			&&  ch.sample_pos >= 0 && static_cast<size_t>(ch.sample_pos) < sample.size()) {
				O = sample[static_cast<size_t>(ch.sample_pos)] * (ch.volume / 64.) * (ch.v_fade / 65535.);
				auto Tv = static_cast<double>(ch.Venv_tick);
				auto Tp = static_cast<double>(ch.Penv_tick);
				if (ch.inst->get_volume_type() & 1) {
					const auto &Venv = ch.inst->get_volume_envelope();
					O *= linterp(Venv, Tv, 64) / 64;
				}
				if (ch.inst->get_panning_type() & 1) {
					const auto &Penv = ch.inst->get_panning_envelope();
					P += (linterp(Penv, Tp, 32) - 32) * (128 - std::abs(P - 128)) / 32;
				}
			}
			P = std::min(std::max(0., P / 255), 1.);

			L += O * (global_state.global_volume / 64.) * std::sqrt(1. - P);
			R += O * (global_state.global_volume / 64.) * std::sqrt(P);
			if (out[i].size() > 2)
				out[i][j + 2] = static_cast<sword>(std::min(std::max(-32768L, std::lround(O)), 32767L));

			// avansare in sample in fct de viteza
			ch.sample_pos += ch.loop_dir * period2freq(ch.period + ch.p_temp , global_state.linear) / rate;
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
	const auto &T = m->get_patterns()[pot[global_state.song_pos]].get_table();
	if (nice_mode && global_state.first_tick)
		std::cerr << " | ";
	for (size_t i = 0; i < chst.size(); ++i) {
		auto &state = chst[i];
		if (nice_mode && global_state.first_tick)
			std::cerr << state.cell << " | ";
		if (global_state.first_tick) {
			state.cell = T[global_state.row][i];
			state.cell.effect_type = T[global_state.row][i].effect_type;
			state.cell.effect_parameter = T[global_state.row][i].effect_parameter;
		}

		if (global_state.first_tick)
			process_cell_tick0_init(state.cell, state,
			   (state.cell.volume_column_byte & 0xF0) == 0xF0
			|| (state.cell.effect_type == 3)
			|| (state.cell.effect_type == 5));

		state.p_temp = 0;
		if (state.v_fade < 65535) {
			if (state.v_fade < 2 * state.faderate) {
				state.v_fade = 0;
				state.active = false;
			} else state.v_fade -= 2 * state.faderate;
		}
		//
		// efecte #1 (vol)
		//
		byte V = state.cell.volume_column_byte, Vx = V & 0x0F;
		auto voleff = Effects::Vol::dispatch_voleff(V);
		if (voleff) {
			auto ptr = voleff.get();
			ptr->run(global_state, state.cell, state, V, Vx);
			if (!nice_mode && Vx > 0x50)
				std::cerr << "Detected volume column effect ("
			              << volumecol2str(V) << ", " << *ptr << ")\n";
		} else if (!nice_mode && V)
			std::cerr << "Bad voleffect " << byte2hexstr(V) << '\n';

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
		effs[i] = Effects::dispatch_eff(E, x);
		if (effs[i]) {
			auto ptr = effs[i].get();
			ptr->run(global_state, state.cell, state, xx, x, y);
			auto try_E = dynamic_cast<const Effects::E_Effect*>(ptr);
			if (try_E && !nice_mode)
				std::cerr << "Detected E-effect (E" << *try_E << ")\n";

		} else if (!nice_mode)
			std::cerr << "Unimplemented effect " << (char)E << byte2hexstr(x)[1] << '\n';

		if (state.inst) {
			const auto &Penv = state.inst->get_panning_envelope();
			const auto &Venv = state.inst->get_volume_envelope();
			auto Pidx = static_cast<int>(state.inst->get_panning_sustain_point());
			auto Vidx = static_cast<int>(state.inst->get_volume_sustain_point());
		
			auto wanna_sustain = [](const vector<EnvPoint> &env, size_t tick, int match) {
				for (const auto &it : env)
					if (it.idx == match)
						return tick >= it.x;
				return false;
			};
			auto Ptype = state.inst->get_panning_type();
			auto Vtype = state.inst->get_volume_type();
			if (Ptype & 1) {
				bool hold = (Ptype & 2) && !state.key_off && wanna_sustain(Penv, state.Penv_tick, Pidx);
				if (!hold)
					++state.Penv_tick;
			}
			if (Vtype & 1) {
				bool hold = (Vtype & 2) && !state.key_off && wanna_sustain(Venv, state.Venv_tick, Vidx);
				if (!hold)
					++state.Venv_tick;
			}
		}
	}
	if (nice_mode && global_state.first_tick)
		std::cerr << '\n';

	// from pollak.thebe.de/b/the-xm-format:
	global_state.first_tick = false;
	if (++global_state.tick >= global_state.tempo) {
		global_state.tick = 0;
		if (global_state.repeat_row > 0) --global_state.repeat_row;
		else {
			global_state.first_tick = true;
			if (++global_state.row >= T.size())
				global_state.pattern_break = true;
		}
		if (global_state.row_jump || global_state.pattern_break) {
			global_state.row = global_state.row_jump_target;
			global_state.row_jump_target = 0; // bug E6x
		}
		if (global_state.pattern_break) {
			if (nice_mode)
				std::cerr << cursor_bottom_left;
			global_state.song_pos = global_state.new_song_pos;
			if (global_state.song_pos >= m->get_song_length())
				global_state.song_pos = m->get_restart_position();
			global_state.new_song_pos = global_state.song_pos + 1;
			global_state.row_jump_target = 0;
		}
		if (global_state.row >= T.size())
			global_state.row = 0; // bug play garbage
		global_state.row_jump = global_state.pattern_break = false;
	}
}

}
