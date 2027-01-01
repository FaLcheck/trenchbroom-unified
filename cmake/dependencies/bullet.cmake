# Bullet Physics (ReyondBroom port): used by the Settle tool for rigid-body
# brush placement simulation. Fetched with CPM like every other dependency.
# Bullet's bundled examples/demos/tests and GL dependencies are not needed.
#
# The upstream repository was rewritten as Bullet 4 and no longer carries the 3.25 tag
# or its history, so the 3.25 release is fetched from the Robotics Library fork, which
# still has it.
set(CMAKE_POLICY_VERSION_MINIMUM 3.10)
set(_tb_saved_build_shared_libs ${BUILD_SHARED_LIBS})
set(BUILD_SHARED_LIBS OFF)
CPMAddPackage(
  URI "gh:roboticslibrary/bullet3#3.25"
  OPTIONS
    "BUILD_BULLET2 ON"
    "BUILD_BULLET3 OFF"
    "BUILD_EXTRAS OFF"
    "BUILD_OPENGL3_DEMOS OFF"
    "BUILD_CPU_DEMOS OFF"
    "BUILD_UNIT_TESTS OFF"
    "BUILD_PYBULLET OFF"
    "USE_DOUBLE_PRECISION OFF"
    "INSTALL_LIBS OFF"
)
set(BUILD_SHARED_LIBS ${_tb_saved_build_shared_libs})

suppress_dependency_warnings(LinearMath)
suppress_dependency_warnings(BulletCollision)
suppress_dependency_warnings(BulletDynamics)
apply_sanitizer_options(LinearMath)
apply_sanitizer_options(BulletCollision)
apply_sanitizer_options(BulletDynamics)
