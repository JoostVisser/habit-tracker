#
# This file is the default set of rules to compile a Pebble application.
#
# Feel free to customize this to your needs.
#
import os
import time

top = '.'
out = 'build'


def options(ctx):
    ctx.load('pebble_sdk')


def configure(ctx):
    """
    This method is used to configure your build. ctx.load(`pebble_sdk`) automatically configures
    a build for each valid platform in `targetPlatforms`. Platform-specific configuration: add your
    change after calling ctx.load('pebble_sdk') and make sure to set the correct environment first.
    Universal configuration: add your change prior to calling ctx.load('pebble_sdk').
    """
    ctx.load('pebble_sdk')


def build(ctx):
    ctx.load('pebble_sdk')

    build_worker = os.path.exists('worker_src')
    binaries = []

    cached_env = ctx.env
    for platform in ctx.env.TARGET_PLATFORMS:
        ctx.env = ctx.all_envs[platform]
        # Developer builds: `HABITZ_TIMING=1 pebble build` logs frame times (src/c/hzlog.h), and
        # `TWEEN_MS=12000 pebble build` slows the tweens down for screenshots.
        for name in ('HABITZ_TIMING', 'TWEEN_MS'):
            if os.environ.get(name):
                ctx.env.append_value('DEFINES', '{}={}'.format(name, os.environ[name]))
        sources = ctx.path.ant_glob('src/c/**/*.c')
        # `HABITZ_DEMO_DAYS=120 pebble build` replaces the habits on the watch with demo habits, once
        # per build: that is what the build time is for.
        if os.environ.get('HABITZ_DEMO_DAYS'):
            sources += ctx.path.ant_glob('demo/*.c')
            ctx.env.append_value('DEFINES', [
                'HABITZ_DEMO_DAYS={}'.format(os.environ['HABITZ_DEMO_DAYS']),
                'HABITZ_DEMO_BUILD={}'.format(int(time.time())),
            ])
        ctx.set_group(ctx.env.PLATFORM_NAME)
        app_elf = '{}/pebble-app.elf'.format(ctx.env.BUILD_DIR)
        ctx.pbl_build(source=sources, target=app_elf, bin_type='app')

        if build_worker:
            worker_elf = '{}/pebble-worker.elf'.format(ctx.env.BUILD_DIR)
            binaries.append({'platform': platform, 'app_elf': app_elf, 'worker_elf': worker_elf})
            ctx.pbl_build(source=ctx.path.ant_glob('worker_src/c/**/*.c'),
                          target=worker_elf,
                          bin_type='worker')
        else:
            binaries.append({'platform': platform, 'app_elf': app_elf})
    ctx.env = cached_env

    ctx.set_group('bundle')
    ctx.pbl_bundle(binaries=binaries,
                   js=ctx.path.ant_glob(['src/pkjs/**/*.js',
                                         'src/pkjs/**/*.json',
                                         'src/common/**/*.js']),
                   js_entry_file='src/pkjs/index.js')
