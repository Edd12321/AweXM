#define MINIAUDIO_IMPLEMENTATION
#define STB_IMAGE_IMPLEMENTATION

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <mutex>
#include <sstream>
#include <typeinfo>
#include <type_traits>
#include <utility>

#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <miniaudio.h>
#include <nfd.hpp>
#include <stb_image.h>

#include "Effect.hpp"
#include "Module.hpp"
#include "Player.hpp"
#include "logo.hpp"
#include "util.hpp"

#undef min
#undef max

// we are golang now boys
template<typename F>
struct deferrer {
	F f;
	~deferrer() {
		f();
	}
};
enum class dummy {};
template<typename F>
deferrer<std::decay_t<F>> operator+(dummy, F &&f) {
	return { std::forward<F>(f) };
}
#define defer_concat_impl(a, b) a##b
#define defer_concat(a, b) defer_concat_impl(a, b)
#ifdef __COUNTER__
	#define defer auto defer_concat(defer, __COUNTER__) = dummy{} + [&]
#else
	#define defer auto defer_concat(defer, __LINE__) = dummy{} + [&]
#endif
//

// miniaudio stuff
struct MiniCtx {
	AweXM::Player *p = nullptr;
	std::vector<std::vector<AweXM::sword>> buf;
	double rate = 48000;
	bool paused = false;
	std::mutex mut;
};

void bg() {
	ImGuiViewport *viewport = ImGui::GetMainViewport();
	ImDrawList *list = ImGui::GetBackgroundDrawList();
	float w = viewport->Size.x;
	float h = viewport->Size.y;
	float xS = viewport->Pos.x;
	float yS = viewport->Pos.y;
	
	//
	// CHANGEME
	//
	static const ImU32 gri1 = IM_COL32(11, 11, 11, 255);
	static const ImU32 gri2 = IM_COL32(90, 90, 90, 255);
	static const int len = 7;
	static const int thick = 2;

	list->AddRectFilled(ImVec2(xS, yS), ImVec2(xS + w, yS + h), gri2);
	for (int o = 0; o < static_cast<int>(h + w); o += len) {
		auto O = static_cast<float>(o);
		list->AddLine(ImVec2(xS, yS + O),
		              ImVec2(xS + O, yS),
		              gri1, thick);
	}
}

void callback(ma_device *dev, void *out, [[maybe_unused]] const void *in, ma_uint32 fc) {
	auto *out16 = static_cast<int16_t*>(out);
	auto ctx = static_cast<MiniCtx*>(dev->pUserData);
	std::lock_guard<std::mutex> g(ctx->mut);
	if (!ctx->p->get_module() || ctx->paused) {
		std::fill_n(out16, fc * 2, 0);
		return;
	}
	std::size_t nc = ctx->p->get_module()->get_number_of_channels();
	if (ctx->buf.size() < fc || (!ctx->buf.empty() && ctx->buf[0].size() < 2 + nc))
		ctx->buf = std::vector<std::vector<AweXM::sword>>(fc, std::vector<AweXM::sword>(2 + nc));
	ctx->p->render(ctx->buf, fc, ctx->rate);
	for (ma_uint32 i = 0; i < fc; ++i) {
		out16[2 * i] = ctx->buf[i][0];
		out16[2 * i + 1] = ctx->buf[i][1];
	}
}
//

void main_gui(AweXM::Module &mod, AweXM::Player &p, MiniCtx &ctx, GLFWwindow *win) {
	static AweXM::word song_pos = 0;
	static bool about_win = false;
	static GLuint tex = 0;
	static int w = 0, h = 0;

	bg();
	//-------------------------------------------------------------------------------------------------------------
	// bar
	//-------------------------------------------------------------------------------------------------------------
	if (ImGui::BeginMainMenuBar()) {
		defer {
			ImGui::EndMainMenuBar();
		};
		
		if (ImGui::BeginMenu("File")) {
			defer {
				ImGui::EndMenu();
			};

			if (ImGui::MenuItem("New (WIP)")) {
				// WIP
			}
			if (ImGui::MenuItem("Open")) {
				NFD::UniquePath path;
				nfdfilteritem_t item[] = { { "Fasttracker II Module", "xm" } };
				nfdresult_t result = NFD::OpenDialog(path, item, 1);
				if (result == NFD_OKAY) {
					try {
						std::lock_guard<std::mutex> g(ctx.mut);
						mod = AweXM::Module(path.get());
						p.load(mod);
					} catch (std::exception const& err) {
						std::cerr << "File selector threw " << typeid(err).name()
						          << " and message what(): " << err.what() << '\n';
					}
				} else if (result == NFD_ERROR)
					std::cerr << "NFD error\n";
			}
			if (ImGui::MenuItem("Exit")) {
				glfwSetWindowShouldClose(win, GLFW_TRUE);
			}
		}
		if (ImGui::MenuItem("About"))
			about_win = true;
		if (about_win) {
			bool abt = ImGui::Begin("About", &about_win);
			defer {
				ImGui::End();
			};
			if (abt) {
				int c;
				unsigned char *pix = stbi_load_from_memory(
					AweXM::logo, static_cast<int>(AweXM::logo_len),
					&w, &h, &c, 0);
				if (pix == nullptr)
					throw AweXM::gui_exception("Could not load logo");
				defer {
					stbi_image_free(pix);
				};
				if (!tex) {
					glGenTextures(1, &tex);
					glBindTexture(GL_TEXTURE_2D, tex);
					glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
					glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
					glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, pix);
				}
				ImGui::Image((ImTextureID)(intptr_t)tex, ImVec2(static_cast<float>(w), static_cast<float>(h)));
				ImGui::TextLink("https://github.com/Edd12321/AweXM");
				ImGui::Text("%s", "v0.2");
			}
		}
	}

	song_pos = p.get_song_pos();
	const auto &pot = mod.get_pattern_order_table();
	if (pot.empty())
		return;
	const auto &pats = mod.get_patterns();
	auto order = pot[song_pos];
	const auto &pat = pats[order].get_table();
	auto chans = static_cast<int>(pat.empty() ? 0 : pat[0].size());
	auto rows = static_cast<int>(pat.size());
	const auto &instruments = mod.get_instruments();
	
	//-------------------------------------------------------------------------------------------------------------
	// waves
	//-------------------------------------------------------------------------------------------------------------
	bool osc = ImGui::Begin("Oscilloscope");
	defer {
		ImGui::End();
	};
	if (osc) {
		ImVec2 avail = ImGui::GetContentRegionAvail();
		float spc = ImGui::GetStyle().ItemSpacing.x * (static_cast<float>(chans) - 1);
		float W = (avail.x - spc) / static_cast<float>(chans);
		float H = avail.y;
		std::lock_guard<std::mutex> g(ctx.mut);
		for (int ch = 0; ch < chans; ++ch) {
			std::vector<float> buf(ctx.buf.size(), 0.f);
			for (std::size_t i = 0; i < ctx.buf.size(); ++i)
				if (static_cast<std::size_t>(ch) + 2 < ctx.buf[i].size())
					buf[i] = static_cast<float>(ctx.buf[i][ch + 2]) / INT16_MAX;
			auto str = "##Wave" + std::to_string(ch + 1);
			
			std::string instrument_str;
			if (p.get_row() < pat.size()
			&&  static_cast<size_t>(ch) < pat[p.get_row()].size()
			&&  pat[p.get_row()][ch].instrument < instruments.size())
			{ // ugly if
				const auto &instrument = instruments[pat[p.get_row()][ch].instrument];
				const auto &samples = instrument.get_samples();
				instrument_str = instrument.get_name();

				const auto &kma = instrument.get_sample_keymap_assignments();
				auto note = pat[p.get_row()][ch].note;
				if (note < kma.size() && kma[note] < samples.size())
					instrument_str += '\n' + samples[kma[note]].get_name();
			}
			ImGui::PlotLines(str.c_str(), buf.data(), static_cast<int>(buf.size()),
			                 0, instrument_str.c_str(), -1, 1, ImVec2(W, H));
			if (ch + 1 < chans)
				ImGui::SameLine();
		}
	}

	//-------------------------------------------------------------------------------------------------------------
	// pattern view
	//-------------------------------------------------------------------------------------------------------------
	bool pv = ImGui::Begin("Pattern View");
	defer {
		ImGui::End();
	};		
	if (pv) {
		// C * 13 * (fh / fw) + (C + 1) + sX + (2 * C * pad) = W
		// fh = (W - C - sX - 1 - 2 * C * pad) / (13 * (fh / fw) * C);
		ImGui::PushFont(nullptr, 13.f);
		float fhfw = ImGui::CalcTextSize("0").x / 13.f;
		ImGui::PopFont();

		auto chn = static_cast<float>(chans);
		const auto &style = ImGui::GetStyle();
		ImVec2 avail = ImGui::GetContentRegionAvail();
		float fonth = std::max(13.f, (avail.x - chn - style.ScrollbarSize - 1 - 2 * chn * style.CellPadding.x)
		                             / (13 * fhfw * chn));

		if (ImGui::BeginTable("Current Pattern", chans, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg
		                                              | ImGuiTableFlags_ScrollX | ImGuiTableFlags_ScrollY)) {
			defer {
				ImGui::EndTable();
			};

			for (int ch = 0; ch < chans; ++ch)
			ImGui::TableSetupColumn(("Channel #" + std::to_string(ch + 1)).c_str(), ImGuiTableColumnFlags_WidthFixed);
			ImGui::TableSetupScrollFreeze(0, 1);
			ImGui::TableHeadersRow();
			ImGui::TableNextRow(0, static_cast<float>(rows) * fonth);
			int cur_row = p.get_row();
			for (int i = 0; i < rows; ++i) {
				ImGui::TableNextRow();
				if (i == cur_row) {
					ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, IM_COL32(80, 120, 200, 140));
					if (!ctx.paused)
						ImGui::SetScrollHereY();
				}
				else ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, IM_COL32(255, 255, 255, 0));
				ImGui::PushFont(nullptr, fonth);
				defer {
					ImGui::PopFont();
				};
				for (int ch = 0; ch < chans; ++ch) {
					ImGui::TableSetColumnIndex(ch);
					std::stringstream ss;
					ss << pat[i][ch];
					std::string str = ss.str();
					ImGui::Text("%s", str.c_str());
				}
			}
			ImGui::TableNextRow(0, static_cast<float>(rows) * fonth);
		}
	}


	//-------------------------------------------------------------------------------------------------------------
	// play ctrl
	//-------------------------------------------------------------------------------------------------------------
	auto mod_name = p.get_module()->get_module_name() + "###PlayCtrl";
	bool ct = ImGui::Begin(mod_name.c_str());
	defer {
		ImGui::End();
	};
	if (ct) {
		if (ImGui::Button("Play/Pause")) {
			std::lock_guard<std::mutex> g(ctx.mut);
			ctx.paused = !ctx.paused;
		}
		ImGui::SameLine();
		if (ImGui::Button("Reset")) {
			std::lock_guard<std::mutex> g(ctx.mut);
			bool paused_old = ctx.paused;
			ctx.paused = true;
			p.load(*p.get_module());
			ctx.paused = paused_old;
		}
		
		ImGui::SeparatorText("Pattern order table");

		bool po = ImGui::BeginChild("POT", ImVec2(0, 0), 0, ImGuiWindowFlags_HorizontalScrollbar);
		defer {
			ImGui::EndChild();
		};
		if (po) {
			for (size_t i = 0; i < mod.get_song_length(); ++i) {
				bool pat_ok = i == song_pos;
				//if (pat_ok)
				//	ImGui::SetScrollHereX();
				if (!pat_ok)
					ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(.4f, .4f, .4f, 1.f));
				defer {
					if (!pat_ok)
						ImGui::PopStyleColor();
				};
				if (ImGui::Button((std::to_string(pot[i]) + "###POT" + std::to_string(i)).c_str())) {
					std::lock_guard<std::mutex> g(ctx.mut);
					bool paused_old = ctx.paused;
					ctx.paused = true;
					AweXM::Pattern::Cell dummy1;
					AweXM::Player::ChannelState dummy2;
					AweXM::Effects::PositionJump().do_tick0(*ctx.p, dummy1, dummy2, i, 0, 0);
					ctx.paused = paused_old;
				}
				if (i + 1 < pot.size())
					ImGui::SameLine();
			}
		}
	}
}

int main(int argc, char **argv) {
	try {
		char opts[1000] = "";
#define DEFARG(NAME) bool NAME = argc > 1 && !std::strcmp(argv[1], #NAME); \
                     std::strcat(opts, #NAME"|");
		DEFARG(gui)
		DEFARG(dump)
		DEFARG(piperaw)
		DEFARG(pipenice)
		opts[std::strlen(opts) - 1] = '\0';
		if (argc >= 2 && gui) {
			NFD::Guard guard;
			AweXM::Module mod;
			AweXM::Player p;
			if (argc > 2) {
				mod = AweXM::Module(argv[2]);
				p.load(mod);
			}
			auto nc = p.get_module() ? p.get_module()->get_number_of_channels() : 0;
			MiniCtx ctx{
				&p,
				std::vector<std::vector<AweXM::sword>>(512, std::vector<AweXM::sword>(2 + nc)),
				48000,
				true,
				{}
			};
			ma_device_config devcfg  = ma_device_config_init(ma_device_type_playback);
			devcfg.playback.format   = ma_format_s16;
			devcfg.playback.channels = 2;
			devcfg.sampleRate        = static_cast<ma_uint32>(ctx.rate);
			devcfg.dataCallback      = callback;
			devcfg.pUserData         = &ctx;
			ma_device dev;
			if (ma_device_init(nullptr, &devcfg, &dev) != MA_SUCCESS)
				throw AweXM::audio_exception("ma_device_init failure");
			defer { ma_device_uninit(&dev); };
			if (ma_device_start(&dev) != MA_SUCCESS)
				throw AweXM::audio_exception("ma_device_start failure");
			glfwInit();
			GLFWwindow *win = glfwCreateWindow(1280, 720, "AweXM", nullptr, nullptr);
			glfwMakeContextCurrent(win);
			IMGUI_CHECKVERSION();
			ImGui::CreateContext();
			ImGui_ImplGlfw_InitForOpenGL(win, true);
			ImGui_ImplOpenGL3_Init("#version 330");
			while (!glfwWindowShouldClose(win)) {
				glfwPollEvents();
				ImGui_ImplOpenGL3_NewFrame();
				ImGui_ImplGlfw_NewFrame();
				ImGui::NewFrame();
				main_gui(mod, p, ctx, win);
				ImGui::Render();
				int w, h;
				glfwGetFramebufferSize(win, &w, &h);
				glViewport(0, 0, w, h);
				glClear(GL_COLOR_BUFFER_BIT);
				ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
				glfwSwapBuffers(win);
			}
			ImGui_ImplOpenGL3_Shutdown();
			ImGui_ImplGlfw_Shutdown();
			ImGui::DestroyContext();
			glfwDestroyWindow(win);
			glfwTerminate();
		} else if (argc == 3 && dump) {
			AweXM::Module mod(argv[2]);
			std::cout << mod << '\n';
		} else if (argc == 3 && (piperaw || pipenice)) {
			AweXM::Module mod(argv[2]);
			AweXM::Player p;
			p.load(mod);
			p.play(512, 48000, pipenice);
		} else {
			std::cerr << "usage: " << argv[0] << ' ' << opts << " <file>\n";
			return EXIT_SUCCESS; // EXIT_FAILURE;
		}
	} catch (const AweXM::parse_exception &err) {
		std::cerr << "Program threw a parse exception with message what(): "
		          << err.what() << '\n';
		return EXIT_FAILURE;
	} catch (const AweXM::decode_exception &err) {
		std::cerr << "Program threw a decode exception with message what(): "
		          << err.what() << '\n';
		return EXIT_FAILURE;
	} catch (const AweXM::audio_exception &err) {
		std::cerr << "Program threw an audio exception with message what(): "
		          << err.what() << '\n';
	} catch (const AweXM::gui_exception &err) {
		std::cerr << "Program threw a GUI exception with message what(): "
		          << err.what() << '\n';
		return EXIT_FAILURE;
	} catch (const std::exception &err) {
		std::cerr << "Program threw a runtime exception of type " << typeid(err).name()
		          << " and message what(): " << err.what() << '\n';
		return EXIT_FAILURE;
	}
	return EXIT_SUCCESS;
}
