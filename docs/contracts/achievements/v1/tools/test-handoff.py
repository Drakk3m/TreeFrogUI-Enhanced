#!/usr/bin/env python3
"""Host self-test for the pinned RA-POC-01.3 cross-repository handoff.

This verifies *metadata and routing contract consistency*, not that the
generalized runtime has been implemented or accepted on real hardware.
No firmware, SD, or ROM files are modified.
"""
import json
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
CONTRACT = HERE.parent
sys.path.insert(0, str(HERE))
from platform_binding import bind

def verify():
    handoff = json.loads((CONTRACT/'ra-poc-01-3-handoff.json').read_text(encoding='utf-8'))
    assert handoff['kind']=='r36sx-ra-implementation-handoff'
    assert handoff['version']==1
    pinned=handoff['contract']
    assert re.fullmatch(r'[0-9a-f]{40}',pinned['revision'])
    assert pinned['repository']=='Drakk3m/TreeFrogUI-Enhanced'
    assert pinned['schema_major']==1
    for name in ('normative','schema','platform_registry'):
        assert (CONTRACT/pinned[name]).is_file(),name
    schema=json.loads((CONTRACT/pinned['schema']).read_text(encoding='utf-8'))
    assert isinstance(schema,dict)
    mapping=json.loads((CONTRACT/pinned['platform_registry']).read_text(encoding='utf-8'))
    assert mapping['platforms']

    first=handoff['first_provider_acceptance']
    assert first['canonical_platform']=='fc'
    assert first['console_id']==7
    assert first['required_core_basename']=='fceumm_libretro.so'
    assert first['system_ram_bytes']==2048
    assert first['unlock_count']==6 and first['points']==36
    for field in ('reference_rom_sha256','accepted_device_core_sha256'):
        assert re.fullmatch(r'[0-9a-f]{64}',first[field]),field
    assert bind('fc',first['physical_rom_path'],first['console_id'])=='fc'
    assert bind('fc','roms/nes/renamed.nes',first['console_id'])=='fc'
    try:
        bind('sfc',first['physical_rom_path'],first['console_id'])
    except ValueError:
        pass
    else:
        raise AssertionError('Wrong platform must fail closed')
    assert first['progress_slots']==['a.json','b.json']
    assert 'NOT physically accepted' in first['status']

    native=(Path(__file__).resolve().parents[4]/'ra-poc-01-acceptance.md').read_text(
        encoding='utf-8')
    assert first['reference_rom_sha256'] in native
    assert first['accepted_device_core_sha256'] in native
    assert handoff['routing']['canonical_platform_is_not_core']
    assert handoff['routing']['no_global_core_override']

    sdroot='cubegm/enhanced/ra/'
    producer=handoff['producer']
    assert producer['profile_selection_writer']=='Studio only'
    assert producer['authority']=='SQLite'
    assert all(x.startswith(sdroot) for x in producer['immutable_paths'])
    assert all(not x.startswith(sdroot+'progress/') for x in producer['immutable_paths'])
    assert sdroot+'progress/v1' in producer['never_write']
    assert handoff['runtime']['progress_writer']=='PicoArch only'
    assert not handoff['runtime']['official_submission']
    assert not handoff['security']['official_definition_distribution']
    for key,value in handoff['acceptance'].items():
        if key!='contract_host_schema':
            assert value is False,(key,value)
    print('RA-POC-01.3 handoff: PASS (host metadata/routing only)')

if __name__=='__main__':
    verify()
