#pragma once

// All six silhouettes share a 30-unit grid and the app mark's blue ramp.
// Use one gradient coordinate system across the parts of each icon.
namespace aboutIcons {
struct Icon {
    std::string svg;
    explicit Icon(const char *paths)
        : svg(R"svg(<svg xmlns="http://www.w3.org/2000/svg" width="30" height="30" viewBox="0 0 30 30">
          <defs>
            <linearGradient id="blue" gradientUnits="userSpaceOnUse" x1="9" y1="3" x2="20" y2="27">
              <stop offset="0" stop-color="#537CFA"/>
              <stop offset=".48" stop-color="#3B65E8"/>
              <stop offset="1" stop-color="#244BCC"/>
            </linearGradient>
          </defs>
          <g fill="url(#blue)" stroke-linecap="round" stroke-linejoin="round">)svg"
              + std::string(paths) + "</g></svg>") {}
};

inline const Icon author{R"svg(
  <circle cx="13" cy="9" r="5.75"/>
  <path d="M2.5 24.5C2.5 20 7.4 17 13 17s10.5 3 10.5 7.5A2.5 2.5 0 0 1 21 27H5a2.5 2.5 0 0 1-2.5-2.5Z"/>
  <path d="M24.5 3c.8 3 1.5 3.7 4.5 4.5-3 .8-3.7 1.5-4.5 4.5-.8-3-1.5-3.7-4.5-4.5 3-.8 3.7-1.5 4.5-4.5Z"
        fill="#0E9485"/>
)svg"};

inline const Icon repository{R"svg(
  <path d="M7 7v3a5 5 0 0 0 5 5h6a5 5 0 0 0 5-5V7M15 15v8" fill="none" stroke="url(#blue)" stroke-width="3"/>
  <circle cx="7" cy="7" r="4.5"/>
  <circle cx="15" cy="23" r="4.5"/>
  <circle cx="23" cy="7" r="4.5" fill="#0E9485"/>
  <g fill="#FFFFFF">
    <circle cx="7" cy="7" r="1.65"/>
    <circle cx="15" cy="23" r="1.65"/>
    <circle cx="23" cy="7" r="1.65"/>
  </g>
)svg"};

inline const Icon license{R"svg(
  <path d="M4 6a4 4 0 0 1 4-4h9l6 6v14a4 4 0 0 1-4 4H8a4 4 0 0 1-4-4Z"/>
  <path d="M17 2v4a2 2 0 0 0 2 2h4Z" fill="#ADC4FF"/>
  <path d="M9 11h8M9 16h4" fill="none" stroke="#FFFFFF" stroke-width="2.2"/>
  <circle cx="22" cy="22" r="6.75" fill="#0E9485" stroke="#EAF0FF" stroke-width="1.5"/>
  <path d="m19.2 22 1.9 1.9 3.9-4" fill="none" stroke="#FFFFFF" stroke-width="2"/>
)svg"};

inline const Icon framework{R"svg(
  <rect x="2" y="4" width="26" height="22" rx="4.5"/>
  <circle cx="6.5" cy="7.5" r="1.25" fill="#FFFFFF"/>
  <circle cx="10.5" cy="7.5" r="1.25" fill="#FFFFFF"/>
  <path d="M4.5 11h21v10.5a2 2 0 0 1-2 2h-17a2 2 0 0 1-2-2Z" fill="#FFFFFF"/>
  <path d="M4.5 11H11v12.5H6.5a2 2 0 0 1-2-2Z" fill="#B8CEFF"/>
  <rect x="13" y="13.5" width="10" height="4" rx="1.25" fill="#0E9485"/>
  <rect x="13" y="19.5" width="7" height="1.75" rx=".875" fill="#7298FF"/>
)svg"};

inline const Icon font{R"svg(
  <path d="M2.75 23 8.25 7a.55.55 0 0 1 1 0l5.5 16M4.8 17h7.9" fill="none" stroke="url(#blue)" stroke-width="3.25"/>
  <path d="M20 13.75c3.6-2 7.25-1 7.25 2.5V23m0-5.75c-5.4-.7-8 .9-8 3.3 0 3.75 5.4 3.9 8-.15"
        fill="none" stroke="#0E9485" stroke-width="3"/>
)svg"};

inline const Icon json{R"svg(
  <path d="M10 4.5c-6.5 0 0 10.5-7 10.5 7 0 .5 10.5 7 10.5M20 4.5c6.5 0 0 10.5 7 10.5-7 0-.5 10.5-7 10.5"
        fill="none" stroke="url(#blue)" stroke-width="3.5"/>
  <circle cx="15" cy="11.5" r="2.1" fill="#0E9485"/>
  <circle cx="15" cy="18.5" r="2.1" fill="#0E9485"/>
)svg"};

inline void draw(Ui &u, const std::string &id, const Icon &icon, float size) {
    const float inset = size / 8;
    u.stack(id)
        .size(size, size)
        .content([&] {
            u.rect(id + ".bg").size(size, size).radius(11).color("#EAF0FF").build();
            platform::icons::draw(u, id + ".mark", icon.svg, inset, inset, size - 2 * inset,
                                  state.pixelScale);
        })
        .build();
}
} // namespace aboutIcons
