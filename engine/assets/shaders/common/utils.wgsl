fn unpack_rgba(packedColor: u32) -> vec4f
{
    let r = f32((packedColor) & 0xFFu) / 255.0;
    let g = f32((packedColor >> 8) & 0xFFu) / 255.0;
    let b = f32((packedColor >> 16) & 0xFFu) / 255.0;
    let a = f32((packedColor >> 24) & 0xFFu) / 255.0;

    return vec4f(r, g, b, a);
}