#pragma once
#include "Game_state.hpp"
#include "config.hpp"
#include <iostream>
#include <onnxruntime_cxx_api.h>
#include <string>
#include <vector>
// 神經網路基底介面
class Neural_network {
public:
  virtual ~Neural_network()= default;
  // 單筆推論
  virtual void predict(const Game_state& st, std::vector<float>& policy, float& value)= 0;
  // 批次推論
  virtual void predict_batch(const std::vector<Game_state>& states,
      std::vector<std::vector<float>>& policies, std::vector<float>& values)= 0;
};
// ONNX 具體實作
class Onnx_network: public Neural_network {
private:
  Ort::Env env;
  Ort::Session session;
  Ort::MemoryInfo memory_info;
  // 輔助函式：建立帶有 GPU 加速設定的 session
  Ort::Session create_session(const std::string& model_path) {
    Ort::SessionOptions session_options;
    // 1. 限制 ONNX 內部執行緒為 1。
    // 因為外部已經有 256 個 MCTS 執行緒在進行 Batch 平行化了，
    // 若不限制，ONNX 會為每個推論任務又開出多個 CPU 執行緒，導致嚴重卡頓。
    session_options.SetIntraOpNumThreads(1);
    session_options.SetInterOpNumThreads(1);
    // 2. 啟用 CUDA 加速 (指定 device_id = 0)
    OrtCUDAProviderOptions cuda_options;
    cuda_options.device_id= 0;
    session_options.AppendExecutionProvider_CUDA(cuda_options);
    return Ort::Session(env, model_path.c_str(), session_options);
  }
public:
  Onnx_network(const std::string& model_path)
      : env(ORT_LOGGING_LEVEL_WARNING, "AlphaZero"), session(create_session(model_path)),
        memory_info(Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault)) {}
  void predict(const Game_state& st, std::vector<float>& policy, float& value) override {
    std::vector<Game_state> states= { st };
    std::vector<std::vector<float>> policies;
    std::vector<float> values;
    predict_batch(states, policies, values);
    policy= policies[0];
    value= values[0];
  }
  void predict_batch(const std::vector<Game_state>& states,
      std::vector<std::vector<float>>& policies, std::vector<float>& values) override {
    int batch_size= states.size();
    if(batch_size == 0) return;
    std::vector<float> input_tensor_values(batch_size * NUM_EDGES, 0.0f);
    for(int b= 0; b < batch_size; ++b) {
      uint64_t edges= states[b].edges;
      for(int i= 0; i < NUM_EDGES; ++i) {
        if((edges >> i) & 1) { input_tensor_values[b * NUM_EDGES + i]= 1.0f; }
      }
    }
    std::vector<int64_t> input_shape= { batch_size, NUM_EDGES };
    Ort::Value input_tensor=
        Ort::Value::CreateTensor<float>(memory_info, input_tensor_values.data(),
            input_tensor_values.size(), input_shape.data(), input_shape.size());
    const char* input_names[]= { "input_state" };
    const char* output_names[]= { "policy_logits", "value" };
    auto output_tensors= session.Run(
        Ort::RunOptions{ nullptr }, input_names, &input_tensor, 1, output_names, 2);
    const float* policy_logits= output_tensors[0].GetTensorData<float>();
    const float* value_ptr= output_tensors[1].GetTensorData<float>();
    policies.resize(batch_size, std::vector<float>(NUM_EDGES));
    values.resize(batch_size);
    for(int b= 0; b < batch_size; ++b) {
      policies[b].assign(
          policy_logits + b * NUM_EDGES, policy_logits + (b + 1) * NUM_EDGES);
      values[b]= value_ptr[b];
    }
  }
};
