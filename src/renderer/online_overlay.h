#pragma once

// The online HUD (renderer/hud_overlay.h draws it): name tags over other
// players (a dap offer to me over its asker's), small and a bit fuzzy through the CRT like camcorder captions,
// and a notice for a moment: a refusal (red) or a status (neutral). The group's scorecard is with
// the other scorecards (renderer/scorecard_overlay.h). GL-free.

#include "game/message_severity.h"
#include "game/text_assets.h"
#include "renderer/overlay_batch.h"
#include "renderer/render_data.h"

#include <optional>
#include <string>
#include <vector>

#include <glm/mat4x4.hpp>

// With the rangefinder up (`eyepiece_magnification` set), a tag over the figure the eyepiece covers sits over the
// figure's zoomed position and is clipped to the eyepiece's view; one outside it is as without.
void draw_name_tags(overlay_batch& batch, const text_assets& text, const std::vector<render_name_tag>& tags, const glm::mat4& view_proj,
                    std::optional<float> eyepiece_magnification);
// Nothing when `label` is empty.
void draw_notice(overlay_batch& batch, const text_assets& text, const std::string& label, message_severity severity);
