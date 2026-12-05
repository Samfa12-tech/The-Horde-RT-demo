import importlib.util
import json
import pathlib
import csv
from contextlib import redirect_stdout
from io import StringIO
from tempfile import TemporaryDirectory

repo=pathlib.Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('measurement',repo/'tools/analyze-chapter-route-measurement.py')
m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
room_ids=[0x42303148,0x42303143,0x4c414e54,0x42303150]
lighting={'count':4,'emitters':[{'stableId':value} for value in room_ids]}
room_row={'fire_count':'4','fire_ids':';'.join(map(str,room_ids))}
assert m.verify_bellwether_room_fire(room_row,lighting)==frozenset(room_ids)
legacy_lighting={'count':3,'emitters':[{'stableId':value} for value in room_ids[:3]]}
assert m.verify_bellwether_room_fire({'fire_count':'3'},legacy_lighting)==m.BELLWETHER_LEGACY_ROOM_FIRE_IDS
for bad_row,bad_lights in (
        ({'fire_count':'3','fire_ids':';'.join(map(str,room_ids[:3]))}, legacy_lighting),
        ({'fire_count':'4','fire_ids':';'.join(map(str,room_ids[:-1]+[77]))}, lighting),
        ({'fire_count':'4','fire_ids':';'.join(map(str,room_ids[:-1]))}, lighting),
        (room_row, dict(lighting, emitters=[*lighting['emitters'][:3], {'stableId':77}]))):
    try:m.verify_bellwether_room_fire(bad_row,bad_lights)
    except (AssertionError,ValueError):pass
    else:raise AssertionError('Unaccounted room fire admission passed')
row=dict(zip(m.HOST_SPANS,map(str,(10,10,600,10,10,10))))
row.update(host_previous_evidence_ns='5',host_phases_available='1',present_interval_available='1',present_return_interval_ns='650')
assert m.verify_host_phases(row)['host_messages_ns']==600
def reject(**changes):
    candidate=dict(row,**changes)
    try:m.verify_host_phases(candidate)
    except AssertionError:return
    raise AssertionError(('invalid host attribution accepted',changes))
reject(host_previous_evidence_ns='11')
reject(host_messages_ns='599')
reject(host_system_load_ns='-1')
reject(host_phases_available='0')
reject(host_unknown_ns='1')
reject(host_unknown_bytes='1')
reject(host_visible_bytes='-1')
# Actual first two completed frames from the c80df058 Release hardware run.
# This includes the pre-existing memory field that the synthetic row omitted.
fixture=repo/'tests/fixtures/chapter-route-host-phases/schema4-completed-frames.csv'
with fixture.open() as captured:
    actual=list(csv.DictReader(captured))
assert len(actual)==2 and all('host_visible_bytes' in r for r in actual)
assert [r['present_interval_available'] for r in actual]==['0','1']
for captured in actual: m.verify_host_phases(captured)
first={k:'0' for k in m.HOST_FIELDS}
first.update(present_interval_available='0',present_return_interval_ns='0')
assert not any(m.verify_host_phases(first).values())
first['host_messages_ns']='1'
try:m.verify_host_phases(first)
except AssertionError:pass
else:raise AssertionError('first present borrowed bootstrap work')
print('Exact host interval partition, stale/subset/negative/unknown and first-present negatives passed.')


def verify_android_route():
    phases = [(phase, lap) for lap in range(2)
              for phase in ('room', 'doorway-outbound', 'square', 'doorway-inbound')]
    rows = []
    for phase, lap in phases + [('room', 2), ('complete', 2)]:
        for _ in range(1 if phase == 'complete' else 125):
            serial = 100 + len(rows)
            elapsed = (len(rows) + 1) * 67_000_000
            rows.append(dict(phase=phase, station=1, returns=lap, elapsed_ns=elapsed,
                present_return_ns=200_000_000_000 + elapsed, scene_epoch=4, generation=3,
                record_serial=serial, submission_serial=serial, tick=4 * len(rows),
                completion_serial=serial, present_serial=serial, gpu_serial=serial,
                gpu_ns=40_000_000, cpu_cycle_ns=66_000_000, backend='RayTracingPipeline',
                shader_sha256='a' * 64, internal_width=475, internal_height=980,
                output_width=1440, output_height=2971, glass_enabled=0,
                fire_count=4, fire_ids='1110454595;1110454600;1110454608;1279348308',
                tlas_instances=37, blas_owners=28,
                device_local_bytes=231_192_576, host_visible_bytes=78_070_656,
                kit_mask=1, window_mask=0, resident_mask=1, record_keeper_mask=1))

    with TemporaryDirectory() as root:
        report = pathlib.Path(root) / 'bellwether-doorway.csv'

        def analyze(rows, name='analysis.json'):
            with report.open('w', newline='') as output:
                writer = csv.DictWriter(output, fieldnames=rows[0])
                writer.writeheader()
                writer.writerows(rows)
            with redirect_stdout(StringIO()):
                m.analyze_android_bellwether(root, name)

        analyze(rows)
        analyze(rows)
        assert 'openDoorWitness' not in json.loads((report.parent / 'analysis.json').read_text())
        assert json.loads((report.parent / 'analysis.json').read_text())['roomFireAdmission'] == 'stable-emitter-ids-v1'
        rows = [dict(row, tavern_door_mask=1) for row in rows]
        analyze(rows, 'door-analysis.json')
        assert json.loads((report.parent / 'door-analysis.json').read_text())['openDoorWitness']
        for column, bad, message in (
                ('gpu_serial', 0, 'GPU-to-present join'),
                ('record_keeper_mask', 0, 'lost the record keeper'),
                ('tavern_door_mask', 0, 'lost the open tavern door'),
                ('window_mask', 1, 'changed the staffed tavern workload'),
                ('generation', 2, 'changed scene'),
                ('present_return_ns', 0, 'broke the clock')):
            invalid = [dict(rows[0], **{column: bad}), *rows[1:]]
            try:
                analyze(invalid, 'door-analysis.json')
            except ValueError as error:
                assert message in str(error), error
            else:
                raise AssertionError(f'Bad Android frame passed: {column}')
        try:
            analyze(rows[:-1], 'door-analysis.json')
        except ValueError as error:
            assert 'two complete' in str(error), error
        else:
            raise AssertionError('A truncated Android route passed')

        # Old recorder CSVs have no ID column; they are admitted only through
        # the old exact-three-light schema. New four-light CSVs must name IDs.
        legacy = [dict(row) for row in rows]
        for item in legacy:
            item.pop('fire_ids', None)
            if item['phase'] in ('room', 'complete'):
                item['fire_count'] = 3
        analyze(legacy, 'legacy-analysis.json')
        assert json.loads((report.parent / 'legacy-analysis.json').read_text())['roomFireAdmission'] == 'legacy-three-count-only-v1'
        malformed = [dict(row) for row in rows]
        malformed[0]['fire_ids'] = '1110454595;1110454600;1110454608;77'
        try:
            analyze(malformed, 'unaccounted-fire.json')
        except ValueError as error:
            assert 'fire admission' in str(error), error
        else:
            raise AssertionError('An unaccounted room emitter passed')
        malformed = [dict(row) for row in rows]
        malformed[0]['fire_ids'] = '1110454595;1110454600;1110454608'
        try:
            analyze(malformed, 'fire-count-mismatch.json')
        except ValueError as error:
            assert 'fire admission' in str(error), error
        else:
            raise AssertionError('A fire ID/count mismatch passed')


verify_android_route()
print('Android doorway verification rejected stale GPU, missing residents, mixed generations and truncated runs.')


def verify_android_resident_roundtrip(west=False):
    source_ids = {
        'TavernKeeper': 0x4230314b,
        'RecordKeeper': 0x42303252,
        'Artificer': 0x42303541,
        'Salvager': 0x42303553,
    }
    phase_roles = {
        'room': ('TavernKeeper', 'RecordKeeper'),
        'doorway-outbound': ('TavernKeeper', 'Salvager'),
        'east-fork': ('Artificer', 'Salvager'),
        'doorway-inbound': ('TavernKeeper', 'Salvager'),
        'complete': ('TavernKeeper', 'RecordKeeper'),
    }
    phase_sequences = {
        'room': [phase_roles['room']],
        'doorway-outbound': [phase_roles['room'], phase_roles['doorway-outbound'],
                             ('Artificer', 'Salvager')],
        'east-fork': [('Artificer', 'Salvager')],
        'doorway-inbound': [('Artificer', 'Salvager'), phase_roles['doorway-inbound'],
                            phase_roles['room']],
        'complete': [phase_roles['complete']],
    }
    destination = 'stock-yard' if west else 'east-fork'
    if west:
        source_ids['RelicDealer'] = 0x42303644
        town = phase_roles['room']
        dealer = ('TavernKeeper', 'RelicDealer')
        phase_sequences.update({'doorway-outbound': [town, dealer], 'stock-yard': [dealer],
                                'doorway-inbound': [dealer, town]})
    phases = [(phase, lap) for lap in range(2)
              for phase in ('room', 'doorway-outbound', destination, 'doorway-inbound')]
    rows = []
    for phase, lap in phases + [('room', 2), ('complete', 2)]:
        for role0, role1 in phase_sequences[phase]:
            for frame in range(360 if phase == 'stock-yard' else 1 if phase == 'complete' else 55):
                serial = 100 + len(rows)
                elapsed = (len(rows) + 1) * 67_000_000
                rows.append(dict(phase=phase, station=1, returns=lap, elapsed_ns=elapsed,
                    present_return_ns=200_000_000_000 + elapsed, scene_epoch=4, generation=3,
                    record_serial=serial, submission_serial=serial, tick=4 * len(rows),
                    completion_serial=serial, present_serial=serial, gpu_serial=serial,
                    gpu_ns=40_000_000, cpu_cycle_ns=66_000_000, backend='RayTracingPipeline',
                    shader_sha256='a' * 64, internal_width=475, internal_height=980,
                    output_width=1440, output_height=2971, glass_enabled=0,
                    fire_count=4 if phase in ('room', 'complete') else 2,
                    fire_ids=('1110454595;1110454600;1110454608;1279348308'
                              if phase in ('room', 'complete') else '1110454595;1110454600'),
                    tlas_instances=37, blas_owners=28,
                    device_local_bytes=231_192_576, host_visible_bytes=78_070_656,
                    kit_mask=1, window_mask=0, resident_mask=1, record_keeper_mask=1,
                    tavern_door_mask=1,
                    resident_slot0_id=str(source_ids[role0]),
                    resident_slot1_id=str(source_ids[role1])))
                if west:
                    rows[-1].update(stock_head_instances=3, stock_pose_mask=([0, 1, 2, 4][frame % 4]
                        if phase == 'stock-yard' else 0))

    with TemporaryDirectory() as root:
        report = pathlib.Path(root) / ('bellwether-west-roundtrip.csv' if west else 'bellwether-resident-roundtrip.csv')

        def analyze(rows, name='resident-analysis.json'):
            with report.open('w', newline='') as output:
                writer = csv.DictWriter(output, fieldnames=rows[0])
                writer.writeheader()
                writer.writerows(rows)
            with redirect_stdout(StringIO()):
                m.analyze_android_bellwether(root, name, resident_roundtrip=True, west=west)

        analyze(rows)
        summary = json.loads((report.parent / 'resident-analysis.json').read_text())
        assert summary['residentSourceIds'] == source_ids
        swaps = 1 if west else 2
        assert summary['transitionCounts'] == {'outbound': {'1': swaps, '2': swaps},
                                                'inbound': {'1': swaps, '2': swaps}}
        if west:
            assert len(summary['stockYardVisits']) == 2
            assert all(visit['sampledTicks'] == 1436 and visit['poseMasks'] == [0, 1, 2, 4]
                       for visit in summary['stockYardVisits'])
        else:
            assert summary['transitions']['outbound:TavernKeeper+RecordKeeper->TavernKeeper+Salvager']['count'] == 2
            assert summary['transitions']['inbound:Artificer+Salvager->TavernKeeper+Salvager']['count'] == 2
        assert all('worstPresentReturnIntervalMilliseconds' in phase
                   for phase in summary['phases'].values())
        assert 'presentReturnThroughputHz' not in summary
        host_rows = [{key: row[key] for key in
                      ('phase', 'returns', 'submission_serial', 'resident_slot0_id', 'resident_slot1_id')}
                     for row in rows]
        host_proof = m.verify_bellwether_resident_roster(
            host_rows, [None] + [67.0] * (len(host_rows) - 1), west=west)
        assert host_proof['transitionCounts'] == summary['transitionCounts']

        stale = [dict(row) for row in rows]
        stale[230]['resident_slot1_id' if west else 'resident_slot0_id'] = str(
            source_ids['RecordKeeper' if west else 'TavernKeeper'])
        try:
            analyze(stale, 'stale-roster.json')
        except ValueError as error:
            assert ('stale resident roster' in str(error) or
                    'wrong resident pair sequence' in str(error)), error
        else:
            raise AssertionError('A stale destination resident roster passed')

        faulty_join = [dict(row) for row in rows]
        faulty_join[230]['gpu_serial'] = 0
        try:
            analyze(faulty_join, 'faulty-join.json')
        except ValueError as error:
            assert 'GPU-to-present join' in str(error), error
        else:
            raise AssertionError('A faulty resident-roundtrip timing join passed')

        if west:
            missing_head = [dict(row) for row in rows]
            missing_head[230]['stock_head_instances'] = 2
            try:
                analyze(missing_head, 'missing-head.json')
            except ValueError as error:
                assert 'three submitted head instances' in str(error), error
            else:
                raise AssertionError('Accepted a missing stock head during the measured dwell')


verify_android_resident_roundtrip()
verify_android_resident_roundtrip(west=True)
print('Android resident round-trip verification accepted exact roles and rejected stale roster and faulty timing join.')


def verify_fsr_runtime_log():
    with TemporaryDirectory() as temp:
        capture = pathlib.Path(temp) / 'radeon.run'
        root = capture / 'bellwether-track-v1'
        root.mkdir(parents=True)
        log = capture.parent / 'radeon.run.stderr.log'
        run = dict(preset='Balanced', internal=[724, 472], output=[1232, 803])
        def selected(version):
            return f'HORDE_FSR_PROVIDER version="{version}" id=17700776140660019206 quality=Balanced render=724x472 output=1232x803'
        def presented(version):
            return f'HORDE_FSR_PRESENTED version="{version}" frames=1'
        for version in ('3.1.6', '4.1.2'):
            log.write_text('\n'.join((selected(version), presented(version))))
            assert m.verify_fsr_provider(root, run) == {
                'version': version, 'id': '17700776140660019206', 'firstPresentationVerified': True}
        for lines, reason in [
                ([selected('3.1.6')], 'Missing successful presentation'),
                ([presented('3.1.6')], 'does not match'),
                ([selected('3.1.6'), presented('4.1.2')], 'does not match'),
                ([selected('3.1.6'), selected('4.1.2')], 'changed'),
                ([selected('3.1.6').replace('Balanced', 'Quality')], 'preset or extents'),
                ([selected('3.1.6').replace('724x472', '821x535')], 'preset or extents')]:
            log.write_text('\n'.join(lines))
            try:
                m.verify_fsr_provider(root, run)
            except ValueError as error:
                assert reason in str(error), error
            else:
                raise AssertionError(f'Accepted invalid FSR evidence: {reason}')


verify_fsr_runtime_log()


def verify_bellwether_track_extents():
    phases = ('warmup-outbound', 'gate', 'market', 'threshold', 'staffed-interior', 'complete')

    def rows_for(extents, windows):
        rows = []
        for phase in phases:
            count = 1 if phase in ('warmup-outbound', 'complete') else 61
            for frame in range(count):
                serial = len(rows) + 1
                row = dict(phase=phase, submission_serial=serial, tick=serial,
                    gpu_ns=40_000_000, scene_epoch='4', generation='3', backend='RayTracingPipeline',
                    internal_width=extents[0], internal_height=extents[1],
                    output_width=extents[2], output_height=extents[3], shader_sha256='a' * 64)
                if windows:
                    row.update(gpu_status='valid', cpu_eligible='1', wholeFrameCycleCpuMs_ns='41000000')
                else:
                    row.update(completion_serial=serial, present_serial=serial, gpu_serial=serial,
                        cpu_cycle_ns=41_000_000, present_return_ns=serial * 16_000_000)
                rows.append(row)
        return rows

    with TemporaryDirectory() as root:
        root_directory = pathlib.Path(root)

        def analyze(rows, windows, name, declared_extents=None, profile=None):
            directory = root_directory / pathlib.Path(name).stem
            directory.mkdir()
            filename = 'completed-frames.csv' if windows else 'bellwether-track-v1.csv'
            with (directory / filename).open('w', newline='') as output:
                writer = csv.DictWriter(output, fieldnames=rows[0])
                writer.writeheader()
                writer.writerows(rows)
            if windows:
                internal = declared_extents[:2] if declared_extents else (
                    int(rows[0]['internal_width']), int(rows[0]['internal_height']))
                output = declared_extents[2:] if declared_extents else (
                    int(rows[0]['output_width']), int(rows[0]['output_height']))
                manifest = {
                    'complete': True,
                    'internal': list(internal), 'output': list(output)}
                if profile is not None:
                    manifest['reconstruction'] = profile[0]
                    manifest['preset'] = profile[1]
                (directory / 'run.json').write_text(json.dumps(manifest))
            with redirect_stdout(StringIO()):
                m.analyze_bellwether_track(directory, name)
            return json.loads((directory / name).read_text())

        android = analyze(rows_for((640, 360, 1280, 720), False), False, 'android.json')
        assert android['platform'] == 'Android' and android['internal'] == [640, 360] and android['output'] == [1280, 720]
        mobile = rows_for((640, 360, 1280, 720), False)
        for row in mobile:
            row['reconstruction'] = 'temporal'
        assert analyze(mobile, False, 'android-temporal.json')['reconstruction'] == 'temporal'
        mobile[-1]['reconstruction'] = 'off'
        try:
            analyze(mobile, False, 'android-mixed.json')
        except ValueError as error:
            assert 'changed' in str(error), error
        else:
            raise AssertionError('A run that changed reconstruction during measurement passed')
        windows = analyze(rows_for((1920, 1080, 1920, 1080), True), True, 'windows.json')
        assert windows['platform'] == 'Windows' and windows['internal'] == [1920, 1080] and windows['output'] == [1920, 1080]

        # A private vendor run retains its observed input, actual output and
        # preset. Allow it only when the runner and the presented frames agree.
        for mode, preset, width, height in [('fsr', 'Quality', 1280, 720),
                ('fsr', 'Balanced', 1129, 635), ('dlss-sr', 'Quality', 1280, 720),
                ('dlss-rr', 'Quality', 1280, 720)]:
            vendor = rows_for((width, height, 1920, 1080), True)
            for row in vendor:
                row['reconstruction'] = mode
            verified = analyze(vendor, True, f'{mode}-{preset}.json', profile=(mode, preset))
            assert verified['internal'] == [width, height] and verified['output'] == [1920, 1080]
            assert verified['reconstruction'] == mode and verified['preset'] == preset

        def reject(rows, message, name='invalid.json', declared_extents=None, profile=None):
            try:
                analyze(rows, True, name, declared_extents, profile)
            except ValueError as error:
                assert message in str(error), error
            else:
                raise AssertionError(f'Invalid Windows track passed: {message}')

        reject(rows_for((640, 360, 1280, 720), True), 'positive equal native')
        reject(vendor, 'reconstruction mode', 'missing-selection.json')
        reject(vendor, 'reconstruction mode', 'other-selection.json', profile=('dlss-sr', 'Quality'))
        reject(vendor, 'preset', 'invalid-preset.json', profile=('dlss-rr', 'Balanced'))
        enlarged = rows_for((1921, 1080, 1920, 1080), True)
        for row in enlarged:
            row['reconstruction'] = 'fsr'
        reject(enlarged, 'input extent', 'oversized-source.json', profile=('fsr', 'Quality'))
        reject(rows_for((1920, 1080, 1920, 1080), True), 'run.json dimensions differ', 'declared-mismatch.json',
               declared_extents=(1280, 720, 1280, 720))
        changed = rows_for((1920, 1080, 1920, 1080), True)
        changed[2]['output_width'] = 1280
        reject(changed, 'changed graphics extent', 'frame-drift.json')
        try:
            analyze(rows_for((800, 450, 1600, 900), False), False, 'android-rescaled.json')
        except ValueError as error:
            assert 'bellwether-track-v1 requires the fixed 640x360 internal and 1280x720 output extent' in str(error), error
        else:
            raise AssertionError('A rescaled Android track passed')


verify_bellwether_track_extents()
print('Bellwether track validated fixed mobile input, native Windows and explicit SDK presets, rejecting mislabelled runs and dimension drift.')
