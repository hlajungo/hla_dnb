#include "hla_dnb/cli/register_cli.hpp"
#include "hla_dnb/cli/solve.hpp"
#include "hla_dnb/cli/trace.hpp"
#include "hla_dnb/cli/trace_tree.hpp"
#include "hla_dnb/cli/validate.hpp"
namespace hla_dnb::hla_dnb::cli {
void register_cli(CLI::App& app) {
  register_validate(app);
  //register_trace(app);
  register_trace_tree(app);
  register_solve(app);
}
} // namespace hla_dnb::hla_dnb::cli
