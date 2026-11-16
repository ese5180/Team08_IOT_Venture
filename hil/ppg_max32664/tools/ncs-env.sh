# Source this to get the NCS v3.4.0 toolchain + west in the current shell.
T=/opt/nordic/ncs/toolchains/ccc010f809
export PATH="$T/bin:$T/usr/bin:$T/usr/local/bin:$T/opt/bin:$T/opt/nanopb/generator-bin:$T/nrfutil/bin:$T/opt/zephyr-sdk/gnu/arm-zephyr-eabi/bin:$PATH"
export GIT_EXEC_PATH="$T/Cellar/git/2.52.0/libexec/git-core"
export GIT_TEMPLATE_DIR="$T/Cellar/git/2.52.0/share/git-core/templates"
export NRFUTIL_HOME="$T/nrfutil/home"
export ZEPHYR_TOOLCHAIN_VARIANT=zephyr/gnu
export ZEPHYR_SDK_INSTALL_DIR="$T/opt/zephyr-sdk"
export ZEPHYR_BASE=/opt/nordic/ncs/v3.4.0/zephyr
