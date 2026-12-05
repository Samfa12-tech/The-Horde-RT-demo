"""Reproduce the fixed private chapter forest payload; no device or release action."""
import argparse
import hashlib
import importlib.util
import json
import os
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'assets/models/world/source/forest-surroundings-v1'
RUNTIME = ROOT / 'assets/models/world/runtime/forest-surroundings-v1'
CROWN_RECIPE = SOURCE.parent / 'bellwether-woodland-v1/crown-v2.py'
NAMES = ('pine-middle.glb', 'alder-middle.glb', 'pine-far.glb', 'alder-far.glb',
         'boundary-panel.glb', 'woodland-low-fern.glb')


def outputs():
    spec = importlib.util.spec_from_file_location('forest_author', SOURCE / 'author.py')
    author = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(author)
    for name, data in author.produce().items():
        if (SOURCE / name).read_bytes() != data:
            raise ValueError('Stale authored source: ' + name)
    files = {name: (SOURCE / 'candidates' / name).read_bytes() for name in NAMES}
    crown_spec = importlib.util.spec_from_file_location('woodland_crown_recipe', CROWN_RECIPE)
    crown = importlib.util.module_from_spec(crown_spec)
    crown_spec.loader.exec_module(crown)
    for species in ('pine', 'alder'):
        name = f'{species}-middle.glb'
        original = files[name]
        repaired, _ = crown.candidate(species, original)
        old_stats, new_stats = author.inspect(original), author.inspect(repaired)
        for key in ('triangles', 'vertices', 'rawNativeBytes', 'embeddedImageSha256'):
            if old_stats[key] != new_stats[key]:
                raise ValueError(f'{name} crown change exceeded the source {key} contract')
        if author.root_tips(original) != author.root_tips(repaired):
            raise ValueError(f'{name} crown change altered trunk grounding')
        files[name] = repaired
    manifest = json.loads((SOURCE / 'candidates/asset.manifest.json').read_text())
    manifest.update(asset='forest-surroundings-v1-runtime', distribution='private-chapter-1.7')
    encode = lambda value: (json.dumps(value, indent=2) + '\n').encode()
    files['asset.manifest.json'] = encode(manifest)
    files['runtime-roster.json'] = encode({
        'schema': 1, 'policy': 'closed-roster', 'asset': 'forest-surroundings-v1',
        'source': 'assets/models/world/source/forest-surroundings-v1',
        'sourceLayoutSha256': hashlib.sha256((SOURCE / 'native-layout.generated.h').read_bytes()).hexdigest(),
        'files': [{'path': name, 'bytes': len(data), 'sha256': hashlib.sha256(data).hexdigest()}
                  for name, data in files.items()],
        'rights': author.RIGHTS,
        'contact': 'Every additional tree has exact rendered lower wood contact; no unreachable-tree exemption.'})
    return files


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    group = parser.add_mutually_exclusive_group(required=True)
    group.add_argument('--write', action='store_true')
    group.add_argument('--check', action='store_true')
    args = parser.parse_args()
    for name, data in outputs().items():
        path = RUNTIME / name
        if args.check:
            if not path.is_file() or path.read_bytes() != data:
                raise ValueError('Stale private runtime payload: ' + name)
        else:
            if path.is_symlink():
                raise ValueError('Linked runtime destination')
            if path.is_file() and path.read_bytes() == data:
                continue
            path.parent.mkdir(parents=True, exist_ok=True)
            with tempfile.NamedTemporaryFile(dir=path.parent, prefix=path.name + '.', delete=False) as stage:
                pending = Path(stage.name)
                stage.write(data)
            try:
                os.replace(pending, path)
            finally:
                pending.unlink(missing_ok=True)
    print('Private forest runtime identity passed (8 fixed files).')
