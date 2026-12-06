#ifndef AWEXM_EFFECT_HPP
#define AWEXM_EFFECT_HPP
#include "Pattern.hpp"
#include "Player.hpp"
#include "util.hpp"

namespace AweXM::Effects {

class Effect {
private:
public:
	virtual void do_tick0(Player&, Pattern::Cell&, Player::ChannelState&, byte, byte, byte) = 0; 
	virtual void do_rest(Player&, Pattern::Cell&, Player::ChannelState&, byte, byte, byte) = 0;
	virtual ~Effect() = default;
};

#define AWEXM_DECL_EFF_B(Base, Name) \
	class Name : public Base { \
	public: \
		void do_tick0(Player&, Pattern::Cell&, Player::ChannelState&, byte, byte, byte) override; \
		void do_rest(Player&, Pattern::Cell&, Player::ChannelState&, byte, byte, byte) override; \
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

static inline shared_ptr<Effect> dispatch_eff(int E, byte x) {
	static const unordered_map<int, shared_ptr<Effect>> tab = {
		{ '3', make_shared<TonePortamento>() },
		{ '4', make_shared<Vibrato>() },
		{ '8', make_shared<SetPanning>() },
		{ '9', make_shared<SampleOffset>() },
		{ 'B', make_shared<PositionJump>() },
		{ 'C', make_shared<SetVolume>() },
		{ 'D', make_shared<PatternBreak>() },
		{ 'F', make_shared<SetSpeed>() },
		{ 'G', make_shared<SetGlobalVolume>() },
		{ 'K', make_shared<KeyOff>() },
		
		{ '0', make_shared<Arpeggio>() },
		{ '1', make_shared<PortamentoUp>() },
		{ '2', make_shared<PortamentoDown>() },
		{ '5', make_shared<VolumeSlideWithTonePortamento>() },
		{ '6', make_shared<VolumeSlideWithVibrato>() },
		{ 'A', make_shared<VolumeSlide>() },
		{ 'H', make_shared<GlobalVolumeSlide>() },
		{ 'P', make_shared<PanningSlide>() }
	
	}, E_tab = {
		{ 0x1, make_shared<FinePortamentoUp>() },
		{ 0x2, make_shared<FinePortamentoDown>() },
		{ 0x4, make_shared<SetVibratoWaveform>() },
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

}

#endif // AWEXM_EFFECT_HPP
