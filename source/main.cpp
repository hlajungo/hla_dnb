#include "completion.hpp"
#include "hla_dnb/cli/register_cli.hpp"
#ifdef ENABLE_LUDII
#include "ludii/cli/register_cli.hpp"
#endif
#include <CLI/CLI.hpp>
#define HLA_DNB_REGISTER_MODULE(subproj, app) ::hla_dnb::subproj::cli::register_cli(app)
int main(int argc, char** argv) {
  CLI::App app{ "Dots and Boxes Unified Toolchain", "hla_dnb" };
  app.require_subcommand(1);
  ::hla_dnb::completion::register_completion(app);
  HLA_DNB_REGISTER_MODULE(hla_dnb, app);
#ifdef ENABLE_LUDII
  HLA_DNB_REGISTER_MODULE(ludii, app);
#endif
  CLI11_PARSE(app, argc, argv);
  return 0;
}
