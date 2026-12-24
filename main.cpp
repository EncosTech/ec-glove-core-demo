#include <ec_glove/pose_calibrator.h>
#include <ec_glove/pose_detector.h>
#include <ec_glove/resources.h>

#include <cstdio>
#include <cstdlib>

using namespace ec_glove;

void Check(const Result& result) {
  if (!result) {
    std::fprintf(stderr, "Core 错误: %s\n", result.message.c_str());
    std::exit(EXIT_FAILURE);
  }
}

int main() {
  const auto side = HandSide::kLeft;

  // 1. 每组都是完整的 50 路原始关节角（rad），按拇、食、中、无名、小指各 10 路排列。
  // 这里用合成数据演示，未赋值的通道为 0。接入时替换为实际采集的整帧。
  JointAngles index_contact{}, middle_contact{}, ring_contact{}, little_contact{};
  index_contact[2] = -0.30;
  index_contact[11] = 0.40;
  middle_contact[2] = -0.10;
  middle_contact[21] = 0.45;
  ring_contact[2] = 0.10;
  ring_contact[31] = 0.50;
  little_contact[2] = 0.30;
  little_contact[41] = 0.55;

  EncoderValidity valid{};
  valid.fill(true);  // 示例中所有帧的 50 路均有效。

  // 2. 空快照只用于取得 V2 默认几何和对应手侧的 URDF，不读取个人标定。
  CalibratorOptions init;
  init.side = side;
  Check(resources::LoadSnapshotPoseInputs(side, {}, init.urdf_xml, init.initial_calibration_yaml));

  Result error;
  auto calibrator = PoseCalibrator::Create(init, &error);
  if (!calibrator)
    Check(error);

  // 3. 四次对指接触，每次传入一帧。
  auto record = [&](CalibrationAction action, const JointAngles& angles) {
    Check(calibrator->Begin(action));
    Check(calibrator->AppendSample(action, angles, valid));
    Check(calibrator->Finish(action));
  };
  record(CalibrationAction::kIndexThumbTipContact, index_contact);
  record(CalibrationAction::kMiddleThumbTipContact, middle_contact);
  record(CalibrationAction::kRingThumbTipContact, ring_contact);
  record(CalibrationAction::kLittleThumbTipContact, little_contact);

  // 4. 设置等长手指去畸变和以腕点为中心的等比例缩放。
  Check(calibrator->SetEqualLengthAntiDistortion(true));
  Check(calibrator->SetHandScale(1.0));

  // 5. 完整标定结果直接在内存中传给解算器。
  DetectorOptions options;
  options.side = side;
  options.urdf_xml = init.urdf_xml;
  Check(calibrator->ExportCalibration(options.calibration_yaml));
  auto detector = PoseDetector::Create(options, &error);
  if (!detector)
    Check(error);

  // 6. 每来一帧，只需调用 Update 和 GetPose，无需重复标定。
  JointAngles current_angles{};
  current_angles[2] = -0.25;
  current_angles[11] = 0.90;
  HandPose pose{};
  Check(detector->Update(current_angles, valid));
  Check(detector->GetPose(pose));

  std::puts("MediaPipe   X (m)       Y (m)       Z (m)");
  for (std::size_t i = 0; i < kPoseLandmarkCount; ++i)
    std::printf("%2zu  %12.6f%12.6f%12.6f\n", i, pose[3 * i], pose[3 * i + 1], pose[3 * i + 2]);
}
