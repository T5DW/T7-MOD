#include "bots.hpp"
#include "lua_runtime.hpp"
#include "imgui.h"
#include <array>
#include <cstring>
#include <algorithm>

namespace Bots
{
    void DrawSetup()
    {
        static bool loaded = false;
        static Setup settings;
        static std::array<std::array<char, 32>, 64> names{};
        static int nameCount = 17;
        static std::string status;
        if (!SetupVisible())
        {
            loaded = false;
            return;
        }
        if (!loaded)
        {
            try
            {
                settings = ReadSetup();
                nameCount = static_cast<int>(settings.roster.names.size());
                names = {};
                for (int i = 0; i < nameCount; ++i)
                    std::memcpy(names[i].data(), settings.roster.names[i].data(),
                                settings.roster.names[i].size());
                status.clear();
            }
            catch (const std::exception &e)
            {
                status = e.what();
                settings = {};
                settings.roster.names = {"Bot"};
                nameCount = 1;
                names = {};
                std::strcpy(names[0].data(), "Bot");
            }
            loaded = true;
        }
        ImGui::SetNextWindowSize(ImVec2(710, 610), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing,
                                ImVec2(.5f, .5f));
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(.025f, .04f, .05f, .98f));
        ImGui::PushStyleColor(ImGuiCol_TitleBgActive, ImVec4(.025f, .28f, .36f, 1));
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(.04f, .25f, .32f, 1));
        bool open = true;
        if (ImGui::Begin("BOT SETUP - T7MP-MOD", &open, ImGuiWindowFlags_NoCollapse))
        {
            ImGui::TextColored(ImVec4(.2f, .85f, 1, 1), "NAMES / DIFFICULTY / TEAMS / COUNTS");
            ImGui::Separator();
            int mode = settings.team ? 0 : 1;
            if (ImGui::Combo("Mode", &mode, "Team Deathmatch\0Free-for-All\0"))
            {
                settings.team = mode == 0;
                if (!settings.team)
                {
                    settings.first = std::min(17, settings.first + settings.second);
                    settings.second = 0;
                }
            }
            ImGui::Combo("Difficulty", &settings.roster.difficulty,
                         "Recruit\0Regular\0Hardened\0Veteran\0");
            ImGui::SliderInt(settings.team ? "Allies" : "FFA bots", &settings.first, 0,
                             settings.team ? 6 : 17);
            if (settings.team)
                ImGui::SliderInt("Axis", &settings.second, 0, 6);
            ImGui::Text("%d bots + human players (18 slots maximum)",
                        settings.first + settings.second);
            ImGui::SliderInt("Minimum bot level", &settings.roster.minLevel, 1,
                             settings.roster.maxLevel);
            ImGui::SliderInt("Maximum bot level", &settings.roster.maxLevel,
                             settings.roster.minLevel, 55);
            ImGui::Separator();
            ImGui::SliderInt("Names in roster", &nameCount, 1, 64);
            ImGui::TextDisabled(
                "Edit bots.json here. Names cycle if the bot count exceeds this list.");
            if (ImGui::BeginChild("RosterNames", ImVec2(0, 225), ImGuiChildFlags_Borders))
            {
                for (int i = 0; i < nameCount; ++i)
                {
                    ImGui::PushID(i);
                    ImGui::Text("%02d", i + 1);
                    ImGui::SameLine();
                    ImGui::SetNextItemWidth(-1);
                    ImGui::InputText("##name", names[i].data(), names[i].size());
                    ImGui::PopID();
                }
            }
            ImGui::EndChild();
            if (!status.empty())
                ImGui::TextWrapped("%s", status.c_str());
            if (ImGui::Button("SAVE & APPLY", ImVec2(180, 32)))
            {
                settings.roster.names.clear();
                for (int i = 0; i < nameCount; ++i)
                    settings.roster.names.emplace_back(names[i].data());
                if (SaveSetup(settings, status))
                {
                    auto first = std::to_string(settings.first),
                         second = std::to_string(settings.second);
                    std::string source = "if CoD and CoD.T7MPMod then local m=CoD.T7MPMod;"
                                         "if m.quickPlay and m.quickPlay.pending then "
                                         "m.quickPlay.cancel('Bot settings changed') end;"
                                         "local s=m.nativeTest;if s then s.counts={allies=" +
                                         first + ",axis=" + second + ",ffa=" + first +
                                         "};s.lastPlan=nil end;"
                                         "Engine.SetDvar('bot_difficulty'," +
                                         std::to_string(settings.roster.difficulty) +
                                         ");"
                                         "if not Engine.IsInGame() then Engine.SetGametype('" +
                                         (settings.team ? "tdm" : "dm") +
                                         "') end;"
                                         "Engine.Exec(0,'t7mp_bots " +
                                         (settings.team ? "team " : "ffa ") + first + " " + second +
                                         "');"
                                         "Engine.Exec(0,'t7mp_botinfo');end";
                    LuaRuntime::ExecuteSource(source, "bot_setup_apply");
                    status = "Saved. Names update in the match; difficulty applies when the next "
                             "match starts.";
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("CLOSE", ImVec2(100, 32)))
                open = false;
        }
        ImGui::End();
        ImGui::PopStyleColor(3);
        if (!open)
            CloseSetup();
    }
} // namespace Bots
