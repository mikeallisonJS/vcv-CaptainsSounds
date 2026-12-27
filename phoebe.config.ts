// Phoebe tenant config for mikeallisonJS/vcv-CaptainsSounds.
//
// Phoebe (https://github.com/JesusFilm/phoebe) picks up issues labelled `ready-for-agent`, works each one on a
// `phoebe/` branch in its own clone, runs the gates below, and opens a PR. The rest of what it reads is in .phoebe/.
//
// No import on purpose: the container loads this file from a mount with no node_modules. The fields are
// `PhoebeUserConfig` from phoebe-agent (docs/configuration.md).
//
// The gates are CI's lin-x64 job. Windows and Mac build only in CI, on the PR.

const config = {
  repoSlug: "mikeallisonJS/vcv-CaptainsSounds",
  repoUrl: "https://github.com/mikeallisonJS/vcv-CaptainsSounds.git",
  configDir: ".phoebe",
  installCommand: "sh .phoebe/get-rack-sdk.sh",
  checkCommand:
    'make -j8 EXTRA_FLAGS=-Werror && make -C examples/dbug-sender -j8 RACK_DIR="$PWD/Rack-SDK" EXTRA_FLAGS=-Werror',
  testCommand: "make -C tests",
  readyCommand:
    'make -j8 EXTRA_FLAGS=-Werror && make -C examples/dbug-sender -j8 RACK_DIR="$PWD/Rack-SDK" EXTRA_FLAGS=-Werror && make -C tests',
  defaultProvider: "claude",
  providerEnv: { claude: "ANTHROPIC_AUTH_TOKEN" },
};

export default config;
