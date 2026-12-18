//#include "hla_dnb/cli/trace.hpp"
//#include "hla_dnb/jit/jit.hpp"
//#include "hla_dnb/run/run_trace.hpp"
//#include <memory>
//#include <string>
//namespace hla_dnb::cli {
//struct Trace_args {
  //int h= 3, w= 4;
  //std::string ai= "Negamax_tt";
  //int ai_tt_size= 16777216;
  //// 改為二進位字串
  //std::string edges_bin= "0";
  //int relative_score= 0;
  //int current_player= 0;
  //std::string output_file= "search_tree.bin";
  //uint32_t seed= 42;
//};
//void register_trace(CLI::App& parent) {
  //auto args= std::make_shared<Trace_args>();
  //auto* cmd_public=
      //parent.add_subcommand("trace", "Export full search tree to binary file");
  //cmd_public->add_option("-H,--height", args->h, "Board height")->required();
  //cmd_public->add_option("-W,--width", args->w, "Board width")->required();
  //cmd_public->add_option("--ai", args->ai, "AI class")->required();
  //cmd_public->add_option("--tt_size", args->ai_tt_size, "TT capacity");
  //cmd_public->add_option(
      //"--edges", args->edges_bin, "Initial board edges in Binary string (e.g. 0101)");
  //cmd_public->add_option("--score", args->relative_score, "Initial relative score");
  //cmd_public->add_option("--player", args->current_player, "Initial player 0/1");
  //cmd_public->add_option("-o,--out", args->output_file, "Output binary trace file")
      //->required();
  //cmd_public->add_option("--seed", args->seed, "Base random seed");
  //cmd_public->callback([args]() {
    //jit::Jit_board board{ args->h, args->w };
    //jit::Jit_ai ai{ args->ai, args->ai_tt_size };
    //run::run_trace(board, ai, args->edges_bin, args->relative_score, args->current_player,
        //args->output_file, args->seed);
  //});
  //auto* cmd_worker= parent.add_subcommand("_internal_trace", "");
  //cmd_worker->group("");
  //cmd_worker->add_option("--edges", args->edges_bin);
  //cmd_worker->add_option("--score", args->relative_score);
  //cmd_worker->add_option("--player", args->current_player);
  //cmd_worker->add_option("--out", args->output_file);
  //cmd_worker->add_option("--seed", args->seed);
  //cmd_worker->callback([args]() {
    //run::run_trace_internal(args->edges_bin, args->relative_score, args->current_player,
        //args->output_file, args->seed);
  //});
//}
//} // namespace hla_dnb::cli
