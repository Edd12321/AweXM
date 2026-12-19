#include "Effect.hpp"
#include "Pattern.hpp"
#include "Player.hpp"
#include "util.hpp"
#define EFF_TICK0(Effect) void Effect::do_tick0([[maybe_unused]] Player &p,                 \
                                                [[maybe_unused]] Pattern::Cell &cell,       \
                                                [[maybe_unused]] Player::ChannelState &out, \
                                                [[maybe_unused]] byte xx,                   \
                                                [[maybe_unused]] byte x,                    \
                                                [[maybe_unused]] byte y)
#define EFF_REST(Effect) void Effect::do_rest([[maybe_unused]] Player &p,                 \
                                              [[maybe_unused]] Pattern::Cell &cell,       \
                                              [[maybe_unused]] Player::ChannelState &out, \
                                              [[maybe_unused]] byte xx,                   \
                                              [[maybe_unused]] byte x,                    \
                                              [[maybe_unused]] byte y)
#define DO_REST() do_rest(p, cell, out, xx, x, y)
using namespace AweXM::Effects;
namespace AweXM {

//
//
// normal effects
//
//
shared_ptr<Effect> Effects::dispatch_eff(int E, byte x) {
	static const unordered_map<int, shared_ptr<Effect>> tab = {
		{  0,  make_shared<Nop>() },

		{ '0', make_shared<Arpeggio>() },
		{ '1', make_shared<PortamentoUp>() },
		{ '2', make_shared<PortamentoDown>() },
		{ '3', make_shared<TonePortamento>() },
		{ '4', make_shared<Vibrato>() },
		{ '5', make_shared<VolumeSlideWithTonePortamento>() },
		{ '6', make_shared<VolumeSlideWithVibrato>() },
		{ '8', make_shared<SetPanning>() },
		{ '9', make_shared<SampleOffset>() },
		{ 'A', make_shared<VolumeSlide>() },
		{ 'B', make_shared<PositionJump>() },
		{ 'C', make_shared<SetVolume>() },
		{ 'D', make_shared<PatternBreak>() },
		{ 'F', make_shared<SetSpeed>() },
		{ 'G', make_shared<SetGlobalVolume>() },
		{ 'H', make_shared<GlobalVolumeSlide>() },
		{ 'K', make_shared<KeyOff>() },
		{ 'P', make_shared<PanningSlide>() },
		{ 'R', make_shared<MultiRetrigNote>() },
		{ 'T', make_shared<Tremor>() }
	
	}, E_tab = {
		{ 0x1, make_shared<FinePortamentoUp>() },
		{ 0x2, make_shared<FinePortamentoDown>() },
		{ 0x4, make_shared<SetVibratoWaveform>() },
		{ 0x6, make_shared<LoopPattern>() },
		{ 0x9, make_shared<Retrigger>() },
		{ 0xA, make_shared<FineVolumeSlideUp>() },
		{ 0xB, make_shared<FineVolumeSlideDown>() },
		{ 0xC, make_shared<NoteCut>() },
		{ 0xE, make_shared<PatternDelay>() }
	};

	if (E == 'E') {
		auto fnd = E_tab.find(x);
		if (fnd != E_tab.end())
			return fnd->second;
	} else {
		auto fnd = tab.find(E);
		if (fnd != tab.end())
			return fnd->second;
	}
	return nullptr;
}

std::ostream &Effects::operator<<(std::ostream &out, Effect const &rhs) {
	rhs.display(out);
	return out;
}

EFF_TICK0(Nop) {
}
EFF_REST(Nop) {
}

EFF_TICK0(TonePortamento) {
	if (cell.note < 1 || cell.note > 96 || !out.sample)
		return;
	out.target_period = note2period(
		cell.note - 1 + out.sample->get_relative_note_number(),
		out.sample->get_finetune(),
		p.get_module()->get_linear());
}
EFF_REST(TonePortamento) {
	if (out.period > out.target_period)
		out.period = std::max(out.target_period, out.period - 4 * xx);
	else if (out.period < out.target_period)
		out.period = std::min(out.target_period, out.period + 4 * xx);
}

EFF_TICK0(Vibrato) {
	if (out.vibrato_played) {
		out.p_temp = 2 * y * wave[out.vibrato_wave](out.vibrato_idx);
		out.vibrato_idx = (out.vibrato_idx + x) % 64;
	}
	if (cell.note >= 1 && cell.note <= 96)
		out.vibrato_played = true;
}
EFF_REST(Vibrato) {
	out.p_temp = 2 * y * wave[out.vibrato_wave](out.vibrato_idx);
	out.vibrato_idx = (out.vibrato_idx + x) % 64;
}

EFF_TICK0(SetPanning) {
	out.panning = xx;
}
EFF_REST(SetPanning) {
}

EFF_TICK0(SampleOffset) {
	out.sample_pos = 256 * xx;
}
EFF_REST(SampleOffset) {
}

EFF_TICK0(PositionJump) {
	p.row_jump = p.pattern_break = true;
	p.new_song_pos = xx;
	p.row_jump_target = 0;
}
EFF_REST(PositionJump) {
}

EFF_TICK0(SetVolume) {
	out.volume = xx < 64 ? xx : 64;
}
EFF_REST(SetVolume) {
}

EFF_TICK0(PatternBreak) {
	p.pattern_break = true;
	p.row_jump_target = x * 10 + y;
}
EFF_REST(PatternBreak) {
}

EFF_TICK0(FinePortamentoUp) {
	out.period -= 4 * y;
}
EFF_REST(FinePortamentoUp) {
}

EFF_TICK0(FinePortamentoDown) {
	out.period += 4 * y;
}
EFF_REST(FinePortamentoDown) {
}

EFF_TICK0(SetVibratoWaveform) {
	out.vibrato_wave = y < 2 ? y : 2;
}
EFF_REST(SetVibratoWaveform) {
}

EFF_TICK0(LoopPattern) {
	if (y == 0) {
		if (out.e6x_target_row == -1) {
			out.e6x_counter = 0;
			out.e6x_target_row = p.row;
			out.e6x_target_song_pos = p.song_pos;
		}
	} else if (out.e6x_target_row != -1) {
		if (out.e6x_counter >= y)
			out.e6x_target_row = -1;
		else {
			++out.e6x_counter;
			p.pattern_break = p.row_jump = true;
			p.row_jump_target = out.e6x_target_row;
			p.new_song_pos = out.e6x_target_song_pos;
		}
	}
}
EFF_REST(LoopPattern) {
}

EFF_TICK0(Retrigger) {
	DO_REST();
}
EFF_REST(Retrigger) {
	if (y == 0 || p.get_tick() % y == 0) {
		out.loop_dir = +1;
		out.sample_pos = 0;
	}
}

EFF_TICK0(FineVolumeSlideUp) {
	out.volume = std::min(64, out.volume + y);
}
EFF_REST(FineVolumeSlideUp) {
}

EFF_TICK0(FineVolumeSlideDown) {
	out.volume = std::max(0, out.volume - y);
}
EFF_REST(FineVolumeSlideDown) {
}

EFF_TICK0(NoteCut) {
	DO_REST();
}
EFF_REST(NoteCut) {
	if (p.get_tick() == y)
		out.volume = 0;
}

EFF_TICK0(PatternDelay) {
	p.repeat_row = y;
}
EFF_REST(PatternDelay) {
}

EFF_TICK0(SetSpeed) {
	if (xx == 0)
		return;
	if (xx <= 31)
		p.tempo = xx;
	else p.bpm = xx;
}
EFF_REST(SetSpeed) {
}

EFF_TICK0(SetGlobalVolume) {
	p.global_volume = xx < 64 ? xx : 64;
}
EFF_REST(SetGlobalVolume) {
}

EFF_TICK0(KeyOff) {
	DO_REST();
}
EFF_REST(KeyOff) {
	if (xx == p.get_tick())
		// wip make this fadeout too
		out.active = false;
}

EFF_TICK0(Arpeggio) {
}
EFF_REST(Arpeggio) {
	auto off = 0;
	switch (p.get_tick() % 3) {
	case 0: break;
	case 1: off = x; break;
	case 2: off = y; break;
	}
	if (!out.sample)
		return;
	if (p.get_module()->get_linear()) {
		// p + p_temp = 7680 - 64 * (n + off) - f / 2
		// p = 7680 - 64 * n - f / 2
		// .: p_temp = -64 * off;
		out.p_temp = -64 * off;
	} else {
		out.p_temp = note2period(
			out.cell.note + off - 1 + out.sample->get_relative_note_number(),
			out.sample->get_finetune(),
			false) - out.period;
	}
}

EFF_TICK0(PortamentoUp) {
}
EFF_REST(PortamentoUp) {
	out.period -= 4 * xx;
}
EFF_TICK0(PortamentoDown) {
}
EFF_REST(PortamentoDown) {
	out.period += 4 * xx;
}
EFF_TICK0(VolumeSlideWithTonePortamento) {
}
EFF_REST(VolumeSlideWithTonePortamento) {
	byte pxx = 0, px = 0, py = 0;

	Player::effmem_handle(out, 'A', xx, x, y);
	VolumeSlide().do_rest(p, cell, out, xx, x, y);

	Player::effmem_handle(out, '3', pxx, px, py);
	TonePortamento().do_rest(p, cell, out, pxx, px, py);
}

EFF_TICK0(VolumeSlideWithVibrato) {
}
EFF_REST(VolumeSlideWithVibrato) {
	byte vxx = 0, vx = 0, vy = 0;

	Player::effmem_handle(out, 'A', xx, x, y);
	VolumeSlide().do_rest(p, cell, out, xx, x, y);

	Player::effmem_handle(out, '4', vxx, vx, vy);
	Vibrato().do_rest(p, cell, out, vxx, vx, vy);
}

EFF_TICK0(VolumeSlide) {
}
EFF_REST(VolumeSlide) {
	int v = out.volume;
	if (x)
		v += x;
	else v -= y;
	out.volume = std::min(std::max(0, v), 64);
}

EFF_TICK0(GlobalVolumeSlide) {
}
EFF_REST(GlobalVolumeSlide) {
	int v = p.global_volume;
	if (x)
		v += x;
	else v -= y;
	p.global_volume = std::min(std::max(0, v), 64);
}

EFF_TICK0(PanningSlide) {
}
EFF_REST(PanningSlide) {
	int P = out.panning;
	if (x)
		P += x;
	else P -= y;
	out.panning = std::min(std::max(0, P), 255);
}

EFF_TICK0(MultiRetrigNote) {
	if (1 <= out.cell.note && out.cell.note <= 96)
		return;
	DO_REST();
}
EFF_REST(MultiRetrigNote) {
	if (y == 0)
		return;
	if (++out.rxy_counter >= y) {
		out.sample_pos = 0;
		out.loop_dir = +1;
		Rxy_volchg(out.volume, x);
		out.rxy_counter = 0;
	}
}

EFF_TICK0(Tremor) {
}
EFF_REST(Tremor) {
	if (out.txy_note_on) {
		if (++out.txy_counter >= x + 1) {
			out.txy_counter = 0;
			out.txy_note_on = false;
		}
	} else {
		if (++out.txy_counter >= y + 1) {
			out.txy_counter = 0;
			out.txy_note_on = true;
		}
	}
}

namespace Effects::Vol {
//
//
// volume column effects
//
//

void VolumeEffect::effmem(Player::ChannelState &out, byte Vx) {
	if (mem) {
		xx_ = Vx * 0x10;
		x_ = xx_ >> 4;
		y_ = xx_ & 0x0F;
		Player::effmem_handle(out, mem, xx_, x_, y_);
	}
}

void VolumeEffect::display(std::ostream &out) const {
	e->display(out);
	out << " (V)";
}

void VolumeEffect::run(Player &p, Pattern::Cell &cell, Player::ChannelState &out, byte V, byte Vx) {
	if (p.is_first_tick())
		do_tick0(p, cell, out, V, Vx);
	else do_rest(p, cell, out, V, Vx);
}
void VolumeEffect::do_tick0(Player &p, Pattern::Cell &cell, Player::ChannelState &out, byte V, byte Vx) {
	if (t1) {
		effmem(out, Vx);
		e->do_tick0(p, cell, out,
			f(V, Vx, xx_, x_, y_),
			g(V, Vx, xx_, x_, y_),
			h(V, Vx, xx_, x_, y_));
	}
}
void VolumeEffect::do_rest(Player &p, Pattern::Cell &cell, Player::ChannelState &out, byte V, byte Vx) {
	if (t2) {
		effmem(out, Vx);
		e->do_rest(p, cell, out,
			f(V, Vx, xx_, x_, y_),
			g(V, Vx, xx_, x_, y_),
			h(V, Vx, xx_, x_, y_));
	}
}

shared_ptr<VolumeEffect> dispatch_voleff(int V) {
	static const auto vol = make_shared<SetVolume>();
	static const array<shared_ptr<VolumeEffect>, 10> tab = {
		make_shared<VolumeSlideDown>(),
		make_shared<VolumeSlideUp>(),
		make_shared<FineVolumeSlideDown>(),
		make_shared<FineVolumeSlideUp>(),
		make_shared<SetVibratoSpeed>(),
		make_shared<Vibrato>(),
		make_shared<SetPanningPosition>(),
		make_shared<PanningSlideLeft>(),
		make_shared<PanningSlideRight>(),
		make_shared<TonePortamento>()
	};
	if (V >= 0x10 && V <= 0x50)
		return vol;
	if (V < 0x60)
		return nullptr;
	V >>= 4;
	return tab[V - 6];
}

std::ostream &operator<<(std::ostream &out, VolumeEffect const &rhs) {
	rhs.display(out);
	return out;
}

}

}
