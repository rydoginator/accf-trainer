"""Short, revision-specific paths for Riivolution, with legacy installer support."""
import re


def region_tag(region):
    game, _, revision = region.partition('_')
    if len(game) != 6 or game[:3] != 'RUU' or game[3] not in 'EPJK' or game[4:] != '01':
        raise ValueError(f'Unknown trainer region: {region}')
    rev = int(revision or '0')
    if not 0 <= rev <= 99:
        raise ValueError(f'Invalid revision: {region}')
    return f'{game[3]}{rev:02d}'


def xml_name(region):
    return f'TR{region_tag(region)}.xml'


def asset_root(region):
    return f'tr{region_tag(region)}'


def is_trainer_xml(name):
    return bool(re.fullmatch(r'TR[EPJK][0-9]{2}\.xml|ACCF_Trainer[^/]*\.xml', name, re.IGNORECASE))


def is_asset_root(name):
    return bool(re.fullmatch(r'tr[EPJK][0-9]{2}|accf_trainer_[^/]+', name, re.IGNORECASE))
