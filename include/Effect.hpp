#ifndef AWEXM_EFFECT_HPP
#define AWEXM_EFFECT_HPP
#include "Pattern.hpp"
#include "Player.hpp"
#include "util.hpp"

namespace AweXM::Effects {

//
//
// efecte normale
//
//
class Effect {
private:
public:
	virtual void do_tick0(Player&, Pattern::Cell&, Player::ChannelState&, byte, byte, byte) = 0; 
	virtual void do_rest(Player&, Pattern::Cell&, Player::ChannelState&, byte, byte, byte) = 0;
	void run(Player& p, Pattern::Cell& cell, Player::ChannelState& out, byte xx, byte x, byte y) {
		if (p.is_first_tick()) do_tick0(p, cell, out, xx, x, y);
		else do_rest(p, cell, out, xx, x, y);
	}
	[[nodiscard]] virtual unique_ptr<Effect> clone() const = 0;
	virtual void display(std::ostream &os) const = 0;
	virtual ~Effect() = default;
};

std::ostream &operator<<(std::ostream&, const Effect&);

#define AWEXM_DECL_EFF_B(Base, Name)                                                              \
    class Name : public Base {                                                                    \
    public:                                                                                       \
        void do_tick0(Player&, Pattern::Cell&, Player::ChannelState&, byte, byte, byte) override; \
        void do_rest(Player&, Pattern::Cell&, Player::ChannelState&, byte, byte, byte) override;  \
        [[maybe_unused]] unique_ptr<Effect> clone() const override {                              \
            return make_unique<Name>(*this);                                                      \
        }                                                                                         \
        void display(std::ostream &out) const override {                                          \
            out << #Name;                                                                         \
        }                                                                                         \
    };

#define AWEXM_DECL_EFF(Name) AWEXM_DECL_EFF_B(Effect, Name)

AWEXM_DECL_EFF(Nop)

AWEXM_DECL_EFF(TonePortamento)
AWEXM_DECL_EFF(Vibrato)
AWEXM_DECL_EFF(SetPanning)
AWEXM_DECL_EFF(SampleOffset)
AWEXM_DECL_EFF(PositionJump)
AWEXM_DECL_EFF(SetVolume)
AWEXM_DECL_EFF(PatternBreak)

class E_Effect : public Effect {};
AWEXM_DECL_EFF_B(E_Effect, FinePortamentoUp)
AWEXM_DECL_EFF_B(E_Effect, FinePortamentoDown)
AWEXM_DECL_EFF_B(E_Effect, SetVibratoWaveform)
AWEXM_DECL_EFF_B(E_Effect, FineVolumeSlideUp)
AWEXM_DECL_EFF_B(E_Effect, FineVolumeSlideDown)
AWEXM_DECL_EFF_B(E_Effect, NoteCut)
AWEXM_DECL_EFF_B(E_Effect, PatternDelay)

AWEXM_DECL_EFF(SetSpeed)
AWEXM_DECL_EFF(SetGlobalVolume)
AWEXM_DECL_EFF(KeyOff)

AWEXM_DECL_EFF(Arpeggio)
AWEXM_DECL_EFF(PortamentoUp)
AWEXM_DECL_EFF(PortamentoDown)
AWEXM_DECL_EFF(VolumeSlideWithTonePortamento)
AWEXM_DECL_EFF(VolumeSlideWithVibrato)
AWEXM_DECL_EFF(VolumeSlide)
AWEXM_DECL_EFF(GlobalVolumeSlide)
AWEXM_DECL_EFF(PanningSlide)

shared_ptr<Effect> dispatch_eff(int, byte);

//
//
// efecte coloana volum
//
//
namespace Vol {

class VolumeEffect {
protected:
	[[nodiscard]] virtual byte f([[maybe_unused]] byte V,  [[maybe_unused]] byte Vx,
	                             [[maybe_unused]] byte xx, [[maybe_unused]] byte x, [[maybe_unused]] byte y) const = 0;
	[[nodiscard]] virtual byte g([[maybe_unused]] byte V,  [[maybe_unused]] byte Vx,
	                             [[maybe_unused]] byte xx, [[maybe_unused]] byte x, [[maybe_unused]] byte y) const = 0;
	[[nodiscard]] virtual byte h([[maybe_unused]] byte V,  [[maybe_unused]] byte Vx,
	                             [[maybe_unused]] byte xx, [[maybe_unused]] byte x, [[maybe_unused]] byte y) const = 0;
	char mem;
	shared_ptr<Effect> e;
	byte xx_, x_, y_;
	bool t1, t2;
	
	void effmem(Player::ChannelState &out, byte Vx) {
		if (mem) { xx_ = Vx * 0x10, x_ = xx_ >> 4, y_ = xx_ & 0x0F;
		           Player::effmem_handle(out, mem, xx_, x_, y_); }
	}
public:
	VolumeEffect() = delete;
	VolumeEffect(char mem, shared_ptr<Effect> e, bool t1, bool t2)
			: mem(mem), e(std::move(e))
			, xx_(), x_(), y_()
			, t1(t1), t2(t2) {}
	VolumeEffect(const VolumeEffect &rhs)
			: mem(rhs.mem), e(rhs.e ? shared_ptr<Effect>(rhs.e->clone()) : nullptr)
			, xx_(rhs.xx_), x_(rhs.x_), y_(rhs.y_)
			, t1(rhs.t1), t2(rhs.t2) {}
	virtual ~VolumeEffect() = default;

	[[nodiscard]] virtual unique_ptr<VolumeEffect> clone() const = 0;
	virtual void display(std::ostream&) const = 0;

	void run(Player&, Pattern::Cell&, Player::ChannelState&, byte, byte);
	void do_tick0(Player&, Pattern::Cell&, Player::ChannelState&, byte, byte);
	void do_rest(Player&, Pattern::Cell&, Player::ChannelState&, byte, byte);
};

std::ostream &operator<<(std::ostream&, VolumeEffect const&);

#define AWEXM_DECL_VOLEFF(Name, fret, gret, hret, MEM, D1, D2, T1, T2)                                      \
    class Name : public VolumeEffect {                                                                      \
    private:                                                                                                \
        byte f([[maybe_unused]] byte V,  [[maybe_unused]] byte Vx,                                          \
               [[maybe_unused]] byte xx, [[maybe_unused]] byte x, [[maybe_unused]] byte y) const override { \
            return fret;                                                                                    \
        }                                                                                                   \
        byte g([[maybe_unused]] byte V,  [[maybe_unused]] byte Vx,                                          \
               [[maybe_unused]] byte xx, [[maybe_unused]] byte x, [[maybe_unused]] byte y) const override { \
            return gret;                                                                                    \
        }                                                                                                   \
        byte h([[maybe_unused]] byte V,  [[maybe_unused]] byte Vx,                                          \
               [[maybe_unused]] byte xx, [[maybe_unused]] byte x, [[maybe_unused]] byte y) const override { \
            return hret;                                                                                    \
        }                                                                                                   \
	public:                                                                                                 \
        Name() : VolumeEffect(MEM, dispatch_eff(D1, D2), T1, T2) {}                                         \
        [[nodiscard]] unique_ptr<VolumeEffect> clone() const override {                                     \
            return make_unique<Name>(*this);                                                                \
        }                                                                                                   \
        void display(std::ostream& out) const override {                                                    \
            e->display(out);                                                                                \
            out << " (V)";                                                                                  \
        }                                                                                                   \
    };

//                Name                 f         g  h     Mem      Dispatch   Ticks
AWEXM_DECL_VOLEFF(SetVolume,           V-0x10,   0,  0,     0,      'C',  0,  1,0)
AWEXM_DECL_VOLEFF(VolumeSlideDown,     0,        0, Vx,     0 ,     'A',  0,  0,1)
AWEXM_DECL_VOLEFF(VolumeSlideUp,       0,       Vx,  0,     0 ,     'A',  0,  0,1)
AWEXM_DECL_VOLEFF(FineVolumeSlideDown, 0,      0xB, Vx,     0 ,     'E',0xB,  1,0)
AWEXM_DECL_VOLEFF(FineVolumeSlideUp,   0,      0xA, Vx,     0 ,     'E',0xA,  1,0)
AWEXM_DECL_VOLEFF(SetVibratoSpeed,     0,        0,  0,    '4',      0 ,  0,  1,0)
AWEXM_DECL_VOLEFF(Vibrato,             xx,       x,  y,    '4',     '4',  0,  1,1)
AWEXM_DECL_VOLEFF(SetPanningPosition,  Vx*0x10,  0,  0,     0 ,     '8',  0,  1,0)
AWEXM_DECL_VOLEFF(PanningSlideLeft,    0,        0, Vx,     0 ,     'P',  0,  0,1)
AWEXM_DECL_VOLEFF(PanningSlideRight,   0,        Vx ,0,     0 ,     'P',  0,  0,1)
AWEXM_DECL_VOLEFF(TonePortamento,      xx,       x,  y,    '3',     '3',  0,  1,1)

shared_ptr<VolumeEffect> dispatch_voleff(int);

}

}

#endif // AWEXM_EFFECT_HPP
