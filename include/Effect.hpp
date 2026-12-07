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
	[[nodiscard]] virtual unique_ptr<Effect> clone() const = 0;
	virtual ~Effect() = default;
};

#define AWEXM_DECL_EFF_B(Base, Name)                                                              \
	class Name : public Base {                                                                    \
	public:                                                                                       \
		void do_tick0(Player&, Pattern::Cell&, Player::ChannelState&, byte, byte, byte) override; \
		void do_rest(Player&, Pattern::Cell&, Player::ChannelState&, byte, byte, byte) override;  \
		[[maybe_unused]] unique_ptr<Effect> clone() const override {                              \
			return make_unique<Name>(*this);                                                      \
		}                                                                                         \
	};

#define AWEXM_DECL_EFF(Name) AWEXM_DECL_EFF_B(Effect, Name)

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

class V_Effect : public ::AweXM::Effects::Effect {};
AWEXM_DECL_EFF_B(V_Effect, SetVolume)
AWEXM_DECL_EFF_B(V_Effect, VolumeSlideDown)
AWEXM_DECL_EFF_B(V_Effect, VolumeSlideUp)
AWEXM_DECL_EFF_B(V_Effect, FineVolumeSlideDown)
AWEXM_DECL_EFF_B(V_Effect, FineVolumeSlideUp)
AWEXM_DECL_EFF_B(V_Effect, SetVibratoSpeed)
AWEXM_DECL_EFF_B(V_Effect, Vibrato)
AWEXM_DECL_EFF_B(V_Effect, SetPanningPosition)
AWEXM_DECL_EFF_B(V_Effect, PanningSlideLeft)
AWEXM_DECL_EFF_B(V_Effect, PanningSlideRight)
AWEXM_DECL_EFF_B(V_Effect, TonePortamento)

shared_ptr<Effect> dispatch_eff(int, byte);

}

}

#endif // AWEXM_EFFECT_HPP
