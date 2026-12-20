// Layer 3 preset for Firefox (WebRender gamma_lut.rs) paired with libft_macsmooth.so.
// Copy or append to ~/.mozilla/firefox/<profile>/user.js (restart Firefox after editing).

// Match CoreGraphics _argb32_mark_constdeep gamma = 2.0 curve (WebRender stores 1000x).
// Change to 1800 if you prefer QuartzCore/sRGB-like lighter dark-on-light anti-aliasing.
user_pref("gfx.font_rendering.freetype.gamma", 2000);

// Disable WebRender's extra contrast curve so it does not stack on top of
// libft_macsmooth.so horizontal dilation and vertical _vKernel softening.
user_pref("gfx.font_rendering.freetype.enhanced_contrast", 0);
