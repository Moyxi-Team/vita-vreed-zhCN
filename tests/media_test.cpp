#include "audio/wav.hpp"
#include "input/pdf_gesture.hpp"
#include <stdexcept>
#include <vector>
static void require(bool value) { if(!value)throw std::runtime_error("Media regression"); }
static bool check(std::vector<unsigned char> data) {
  auto* f=std::tmpfile(); require(f!=nullptr);
  std::fwrite(data.data(),1,data.size(),f); std::rewind(f);
  long offset=0; std::uint32_t size=0; const bool valid=vr::wavData(f,offset,size);
  if(valid)require(offset==44&&size==8&&std::ftell(f)==44);
  std::fclose(f); return valid;
}
int main() {
  std::vector<unsigned char> wav={'R','I','F','F',44,0,0,0,'W','A','V','E',
    'f','m','t',' ',16,0,0,0,1,0,2,0,0x80,0xbb,0,0,0,0xee,2,0,4,0,16,0,
    'd','a','t','a',8,0,0,0,1,0,2,0,3,0,4,0};
  require(check(wav));
  auto bad=wav; bad[24]=0; require(!check(bad)); // Wrong sample rate.
  bad=wav; bad[22]=1; require(!check(bad)); // Mono.
  bad=wav; bad[20]=3; require(!check(bad)); // Floating point.
  bad=wav; bad.pop_back(); require(!check(bad)); // Truncated samples.
  bad=wav; bad[40]=7; require(!check(bad)); // Incomplete stereo frame.
  using namespace vr;
  PdfGesture gesture;
  gesture.update({TouchPhase::Down,1,480,270},0,960);
  require(!gesture.update({TouchPhase::Up,1,480,270},60,960).zoom);
  gesture.update({TouchPhase::Down,1,480,270},150,960);
  require(gesture.update({TouchPhase::Up,1,480,270},210,960).zoom);
  gesture.update({TouchPhase::Down,1,480,270},400,960,true);
  auto action=gesture.update({TouchPhase::Move,1,400,230},420,960,true);
  require(action.pan==40&&action.panX==80&&!action.turn);
  require(!gesture.update({TouchPhase::Up,1,400,230},440,960,true).turn);
  gesture.update({TouchPhase::Down,1,480,270},600,960,true);
  gesture.update({TouchPhase::Cancel,1,480,270},610,960,true);
  require(!gesture.update({TouchPhase::Up,1,480,270},620,960,true).zoom);
}
