#include "Mcts_az.hpp"
#include "Onnx_network.hpp" // 引入新實作
#include "Replay_buffer.hpp"
#include <memory>
#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <pybind11/stl_bind.h>
namespace py= pybind11;
PYBIND11_MAKE_OPAQUE(std::vector<Step_record>);
PYBIND11_MODULE(alphazero_core, m) {
  // 註冊基底類別 (需使用 shared_ptr 管理生命週期)
  py::class_<Neural_network, std::shared_ptr<Neural_network>>(m, "NeuralNetwork");
  // 註冊 ONNX 網路實作
  py::class_<Onnx_network, Neural_network, std::shared_ptr<Onnx_network>>(
      m, "OnnxNetwork")
      .def(py::init<const std::string&>(), py::arg("model_path"));
  // 其他紀錄綁定...
  py::class_<Step_record>(m, "StepRecord")
      .def_readonly("edges_low", &Step_record::edges_low)
      .def_readonly("edges_high", &Step_record::edges_high)
      .def_readonly("relative_score", &Step_record::relative_score)
      .def_readonly("current_player", &Step_record::current_player)
      .def_readonly("policy", &Step_record::policy)
      .def_readonly("value", &Step_record::value);
  py::bind_vector<std::vector<Step_record>>(m, "StepRecordVector");
  // 更新 MCTS 綁定，改為接收網路指標
  py::class_<Replay_buffer>(m, "ReplayBuffer")
      .def(py::init<size_t>(), py::arg("capacity")= 100000)
      // 修改這裡：綁定新的平行化函式，並解除 GIL
      .def("run_self_play_parallel", &Replay_buffer::run_self_play_parallel,
          py::call_guard<py::gil_scoped_release>(), py::arg("num_games"), py::arg("nn"),
          py::arg("puct"), py::arg("sims"), py::arg("threads"))
      .def("get_buffer", &Replay_buffer::get_buffer,
          py::return_value_policy::reference_internal)
      .def("size", &Replay_buffer::size)
      .def("clear", &Replay_buffer::clear);
}
