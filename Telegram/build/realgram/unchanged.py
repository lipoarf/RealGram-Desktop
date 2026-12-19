# Lets a build go on from an earlier one. Git gives every checked out file the present time, so Ninja would compile
# everything again. Files that are the same as in the build whose "out" folder was restored get an old time instead.
#
# unchanged.py mark: before the build. unchanged.py save success|failure: after it, notes in "out" what it was built
# from. A failed build may not have come to a changed file and keeps its old object, so such files are not noted.

import os
import subprocess
import sys

OLD = 1577836800
MANIFEST = os.path.join('out', 'realgram_sources.txt')
CHANGED = os.path.join('out', 'realgram_changed.txt')


def read(path):
    if not os.path.exists(path):
        return []
    with open(path, encoding='utf-8', errors='surrogateescape', newline='\n') as file:
        return file.read().splitlines()


def write(path, lines):
    os.makedirs('out', exist_ok=True)
    with open(path, 'w', encoding='utf-8', errors='surrogateescape', newline='\n') as file:
        file.writelines(f'{line}\n' for line in lines)


def sources():
    listing = subprocess.run(
        ['git', 'ls-files', '-z', '-s', '--recurse-submodules'],
        check=True,
        stdout=subprocess.PIPE).stdout.decode('utf-8', 'surrogateescape')
    result = {}
    for entry in listing.split('\0'):
        if entry:
            about, path = entry.split('\t', 1)
            result[path] = about.split()[1]
    return result


def main():
    current = sources()
    if sys.argv[1] == 'save':
        unsure = set() if sys.argv[2] == 'success' else set(read(CHANGED))
        write(MANIFEST, [f'{blob} {path}' for path, blob in current.items() if path not in unsure])
        return
    if not os.path.exists(MANIFEST):
        print('No earlier build: everything is compiled.')
        return
    earlier = {}
    for line in read(MANIFEST):
        blob, path = line.split(' ', 1)
        earlier[path] = blob
    changed = []
    for path, blob in current.items():
        if earlier.get(path) != blob:
            changed.append(path)
        elif os.path.isfile(path):
            os.utime(path, (OLD, OLD))
    write(CHANGED, changed)
    print(f'{len(changed)} of {len(current)} files changed since the earlier build:')
    print('\n'.join(ascii(path) for path in changed[:200]))


main()
