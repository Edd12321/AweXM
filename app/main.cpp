#define MINIAUDIO_IMPLEMENTATION

#include <cstdlib>
#include <cstring>
#include <iostream>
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

#include "Module.hpp"
#include "Player.hpp"

// we are golang now boys
template<typename F>
struct deferrer {
	F f;
	~deferrer() { f(); }
};
enum class dummy {};
template<typename F>
deferrer<std::decay_t<F>> operator+(dummy, F &&f) {
	return { std::forward<F>(f) };
}
#define defer_concat_impl(a, b) a##b
#define defer_concat(a, b) defer_concat_impl(a, b)
#define defer auto defer_concat(defer, __LINE__) = dummy{} + [&]


void main_gui(AweXM::Module &mod, AweXM::Player &p, GLFWwindow *win) {
	if (ImGui::BeginMainMenuBar()) {
		defer { ImGui::EndMainMenuBar(); };
		
		if (ImGui::BeginMenu("File")) {
			defer { ImGui::EndMenu(); };

			if (ImGui::MenuItem("New (TBD)")) {
			}
			if (ImGui::MenuItem("Open")) {
				NFD::UniquePath path;
				nfdfilteritem_t item[] = { { "Fasttracker II Module", "xm" } };
				nfdresult_t result = NFD::OpenDialog(path, item, 1);
				if (result == NFD_OKAY) {
					try {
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
	}

	if (mod.get_patterns().empty() || mod.get_pattern_order_table().empty())
		return;
	auto song_pos = p.get_song_pos();
	auto order = mod.get_pattern_order_table()[song_pos];
	if (mod.get_patterns().empty())
		return;
	const auto &pat = mod.get_patterns()[order].get_table();
	auto chans = static_cast<int>(pat.empty() ? 0 : pat[0].size());
	auto rows = static_cast<int>(pat.size());

	bool pv = ImGui::Begin("Pattern View");
	defer { ImGui::End(); };		
	if (pv) {
		if (ImGui::BeginTable("Current Pattern", chans, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg)) {
			defer { ImGui::EndTable(); };
	
			for (int ch = 0; ch < chans; ++ch)
				ImGui::TableSetupColumn(("Channel #" + std::to_string(ch)).c_str());
			ImGui::TableHeadersRow();
			for (int i = 0; i < rows; ++i) {
				ImGui::TableNextRow();
				if (i == p.get_row())
					ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, IM_COL32(80, 120, 200, 140));
				else ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, IM_COL32(255, 255, 255, 0));
				for (int ch = 0; ch < chans; ++ch) {
					ImGui::TableSetColumnIndex(ch);
					std::stringstream ss;
					ss << pat[i][ch];
					std::string str = ss.str();
					ImGui::Text("%s", str.c_str());
				}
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
				main_gui(mod, p, win);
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
	} catch (const std::exception &err) {
		std::cerr << "Program threw exception of type " << typeid(err).name()
		          << " and message what(): " << err.what() << '\n';
		return EXIT_FAILURE;
	}
	return EXIT_SUCCESS;
}
