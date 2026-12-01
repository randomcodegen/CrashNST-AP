#pragma once
#include <algorithm>
#include <cmath>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace ingame
{
    struct LabelBounds
    {
        float x, y, width, height;
    };
    struct ButtonPanelAnchor
    {
        float x, y, text_width;
        unsigned group = 0;
        bool visible = true;
    };
    struct ButtonPanelRow
    {
        float text_scale = 1.0f;
        std::vector<LabelBounds> bounds;
    };
    inline std::string button_panel_title(std::string title)
    {
        if (title.rfind("Crash 3 - ", 0) == 0)
            return title.substr(10);
        if (title.size() > 10 && title.rfind("Crash ", 0) == 0 && title[7] == ' ' && title[8] == '-' && title[9] == ' ')
            return "C" + title.substr(6, 1) + ": " + title.substr(10);
        return title;
    }
    inline unsigned button_panel_group(const std::string &source)
    {
        if (source.size() != 4 || source[1] != '3' || source[2] < '0' || source[2] > '9' || source[3] < '0' ||
            source[3] > '9')
            return 0;
        const auto number = (source[2] - '0') * 10 + source[3] - '0';
        if (source[0] == 'S' || (source[0] == 'L' && number >= 26 && number <= 30))
            return 6;
        if (source == "L333")
            return 7;
        if (source[0] == 'B' && number >= 1 && number <= 5)
            return number;
        if (source[0] == 'L' && number >= 1 && number <= 25)
            return (number - 1) / 5 + 1;
        return 100 + number;
    }
    inline std::optional<ButtonPanelRow> anchored_button_row(const std::vector<ButtonPanelAnchor> &anchors, float width,
                                                             float height, float preferred_scale = 1.0f)
    {
        constexpr float padding = 4, gap = 4, vertical_padding = 2, margin = 4;
        constexpr float max_shift = 48, line_height = 20, line_count = 4;
        constexpr float extra_height = (line_count - 1) * 2 + vertical_padding * 2;
        const float min_scale = std::min(preferred_scale, 0.6f);
        if (!std::isfinite(width) || !std::isfinite(height) || width <= 2 * margin)
            return std::nullopt;
        ButtonPanelRow result;
        if (anchors.empty())
            return result;
        result.text_scale =
            std::min(preferred_scale, (height - 2 * margin - extra_height) / (line_count * line_height));
        if (result.text_scale < min_scale)
            return std::nullopt;
        std::vector<unsigned> ordered;
        float first_y = height;
        for (unsigned i = 0; i < anchors.size(); ++i)
        {
            const auto &anchor = anchors[i];
            if (!std::isfinite(anchor.x) || !std::isfinite(anchor.y) || !std::isfinite(anchor.text_width) ||
                anchor.text_width < 0)
                return std::nullopt;
            first_y = std::min(first_y, anchor.y);
            if (anchor.visible)
                ordered.push_back(i);
        }
        std::stable_sort(ordered.begin(), ordered.end(),
                         [&](unsigned a, unsigned b) { return anchors[a].x < anchors[b].x; });
        std::vector<float> rightmost(ordered.size());
        const auto half_width = [&](unsigned index, float scale) {
            return anchors[index].text_width * (scale / 2) + padding;
        };
        // reserve room for the panels to the right before picking centres near the buttons
        const auto fits = [&](float scale, float shift) {
            float right_edge = width - margin;
            for (auto i = ordered.size(); i > 0; --i)
            {
                const auto index = ordered[i - 1];
                const auto half = half_width(index, scale);
                const auto latest = std::min(anchors[index].x + shift, right_edge - half);
                if (latest < std::max(anchors[index].x - shift, margin + half))
                    return false;
                rightmost[i - 1] = latest;
                right_edge = latest - half - gap;
            }
            return true;
        };
        if (!fits(result.text_scale, 0))
        {
            // try full-size text first, then find the largest size that fits within reach
            if (!fits(result.text_scale, max_shift))
            {
                float low = min_scale, high = result.text_scale;
                if (fits(low, max_shift))
                    for (unsigned step = 0; step < 10; ++step)
                    {
                        const float scale = (low + high) / 2;
                        if (fits(scale, max_shift))
                            low = scale;
                        else
                            high = scale;
                    }
                result.text_scale = low;
            }
        }
        const auto panel_height = line_count * line_height * result.text_scale + extra_height;
        const auto top =
            std::clamp(first_y - panel_height - 8, margin, std::max(margin, height - panel_height - margin));
        for (unsigned i = 0; i < anchors.size(); ++i)
        {
            const auto half = half_width(i, result.text_scale);
            result.bounds.push_back({anchors[i].x - half, top, 2 * half, panel_height});
        }

        const bool centered = fits(result.text_scale, 0);
        if (centered || fits(result.text_scale, max_shift))
        {
            if (!centered)
            {
                float low = 0, high = max_shift;
                for (unsigned step = 0; step < 9; ++step)
                {
                    const float shift = (low + high) / 2;
                    if (fits(result.text_scale, shift))
                        high = shift;
                    else
                        low = shift;
                }
                fits(result.text_scale, high);
            }
            float left_edge = margin;
            for (unsigned i = 0; i < ordered.size(); ++i)
            {
                const auto index = ordered[i];
                auto &bounds = result.bounds[index];
                const auto half = bounds.width / 2;
                const auto center = std::min(std::max(anchors[index].x, left_edge + half), rightmost[i]);
                bounds.x = center - half;
                left_edge = center + half + gap;
            }
        }
        return result;
    }
    struct ButtonPanelPlacement
    {
        LabelBounds bounds;
        float text_scale;
    };
    inline std::vector<std::optional<ButtonPanelPlacement>> anchored_button_panels(
        const std::vector<ButtonPanelAnchor> &anchors, float width, float height, float preferred_scale = 1.0f)
    {
        std::vector<std::optional<ButtonPanelPlacement>> result(anchors.size());
        std::map<unsigned, std::vector<unsigned>> groups;
        for (unsigned i = 0; i < anchors.size(); ++i)
            groups[anchors[i].group].push_back(i);
        for (const auto &[group, indices] : groups)
        {
            if (std::none_of(indices.begin(), indices.end(), [&](auto i) { return anchors[i].visible; }))
                continue;
            std::vector<ButtonPanelAnchor> complete_row;
            for (const auto i : indices)
                complete_row.push_back(anchors[i]);
            // hidden panels keep the button baseline stable, but consume no text space
            if (const auto row = anchored_button_row(complete_row, width, height, preferred_scale))
                for (unsigned i = 0; i < indices.size(); ++i)
                    if (anchors[indices[i]].visible)
                        result[indices[i]] = ButtonPanelPlacement{row->bounds[i], row->text_scale};
        }
        return result;
    }
} // namespace ingame
