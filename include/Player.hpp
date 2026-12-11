#ifndef AWEXM_PLAYER_HPP
#define AWEXM_PLAYER_HPP
#include "Module.hpp"
#include "Pattern.hpp"
#include "util.hpp"

namespace AweXM::Effects {
	class PositionJump;
	class PatternBreak;
	class Retrigger;
	class NoteCut;
	class PatternDelay;
	class SetSpeed;
	class SetGlobalVolume;
	class GlobalVolumeSlide;
	class LoopPattern;

	class Effect;
}

namespace AweXM {

class Player {
private:
	const Module *m = nullptr;
	bool nice_mode = false;

	double frames_til_tick{};

	size_t tick{};
	// word   pattern{};
	word   row{};
	byte   song_pos{};
	byte   new_song_pos{1};

	word   bpm{};
	word   tempo{};
	word   global_volume{64};

	bool   first_tick{true};
	bool   pattern_break{false};
	bool   row_jump{false};
	byte   row_jump_target{};
	byte   repeat_row{};

	// for homework #2
	array<shared_ptr<Effects::Effect>, 64> effs{};
public:
	struct ChannelState {
		// efect curent
		Pattern::Cell cell;
		bool active{false};
		word memory['Z' + 1][4] = {};

		double sample_pos{};

		double period{}, target_period{}, p_temp{};
		word volume{};
		byte panning{};

		int e6x_counter = 0;
		int e6x_target_song_pos = -1, e6x_target_row = -1;

		int rxy_counter = 0;
		int txy_counter = 0;
		bool txy_note_on = false;

		bool   vibrato_played{false};
		int    vibrato_wave{};
		int    vibrato_idx{};

		const Sample *sample = nullptr;
		sbyte   loop_dir = +1;
	};
private:
	vector<ChannelState> chst;
public:
	void load(const Module &md);
	static void effmem_handle(ChannelState&, int, byte&, byte&, byte&);

	[[nodiscard]] byte get_song_pos() const noexcept;
	[[nodiscard]] word get_row() const noexcept;
	[[nodiscard]] size_t get_tick() const noexcept;
	[[nodiscard]] const Module *get_module() const noexcept;
	[[nodiscard]] bool is_first_tick() const noexcept;
	void make_nice() noexcept;

	friend class Effects::PositionJump;
	friend class Effects::PatternBreak;
	friend class Effects::Retrigger;
	friend class Effects::NoteCut;
	friend class Effects::PatternDelay;
	friend class Effects::SetSpeed;
	friend class Effects::SetGlobalVolume;
	friend class Effects::GlobalVolumeSlide;
	friend class Effects::LoopPattern;

	void play(size_t framecnt = 512, double rate = 48000, bool nice = false);
	void render(vector<vector<sword>>&, size_t, double rate);
	void advance();
	void process_cell_tick0_init(const Pattern::Cell&, ChannelState&, bool portamento = false);
};

}

#endif // AWEXM_PLAYER_HPP
