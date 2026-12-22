def can_build(env, platform):
    env.module_add_dependencies("native_atmosphere", ["noise"])
    return not env["disable_3d"]


def configure(env):
    pass
