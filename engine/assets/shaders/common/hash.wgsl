// https://nullprogram.com/blog/2018/07/31/
fn lowbias32(x: u32) -> u32 {
  x ^= x >> 16;
  x *= 0x7feb352du;
  x ^= x >> 15;
  x *= 0x846ca68bu;
  x ^= x >> 16;
  return x;
}
