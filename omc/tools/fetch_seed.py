#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
fetch_seed.py —— 通过 OMS HTTP 接口拉取 OMC 各模块数据并生成 config/omc.seed.json

用法示例（在 omc/ 目录下）：
    python3 tools/fetch_seed.py --host 172.16.106.53 --host 172.16.97.168 \
        --user admin --password '<接口登录密码>' \
        --samples-dir /path/to/old/rsc/data

说明：
  * 登录：POST http://<host>:<port>/login，body 为 {username, password, auth_mac, auth_ip}，Cookie 由脚本自动维护；
  * 主站点（第一个 --host）拉取全部模块；仍为空的模块依次用后续站点补齐；
  * /data/sec_info 必须按证券代码查询，脚本会依次尝试常见代码；
  * 网关接口在测试环境可能为空，可用 --samples-dir 指向旧工程 rsc/data 目录作为兜底；
  * 生成的记录严格按 config/omc.json 的 Schema 过滤字段并做类型归一化：
      - 数字时间戳（yyyyMMddHHmmss / yyyyMMddHHmmsszzz）转 ISO 8601；
      - 数组字段（如 subscribed_symbols、account_id）以英文逗号拼接；
      - 密码字段统一置空，不把测试环境口令写入示例数据；
      - 角色记录的 permission_ids 由 /data/role_permission 与角色 id 关联后计算。
"""
import argparse
import datetime
import http.cookiejar
import json
import os
import sys
import urllib.parse
import urllib.request

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
DEFAULT_CONFIG = os.path.normpath(os.path.join(SCRIPT_DIR, '..', 'config', 'omc.json'))
DEFAULT_OUT = os.path.normpath(os.path.join(SCRIPT_DIR, '..', 'config', 'omc.seed.json'))

# 模块 key → 旧工程 rsc/data 兜底样例文件
SAMPLE_FALLBACKS = {
    'trade_gateway': 'tradegateway.json',
    'market_gateway': 'marketgateway.json',
    'sec_info': 'sec_info.json',
}

# 旧工程 rsc/data 中数据量较大的样例：用于在实时抓取结果之外追加测试数据，
# 扩大委托 / 成交 / 持仓列表规模以验证分页与 UI 性能。
AUGMENT_SAMPLES = {
    'order': ('response_order_list.json',),
    'execution': ('execution.json', 'response_execution_list.json'),
    'position': ('response_position_list.json',),
}

# 证券交易规则按代码查询时依次尝试的代码
SEC_INFO_CODES = ['000001', '600000', '600519', '300750', '688981', '159912',
                  '510300', '000300', '002594', '601318']

# 单模块采样上限（None 表示全量保留）
ROW_LIMITS = {
    'signlog': 200,  # 登录日志按时间倒序保留最近 200 条
}


# ---------------------------------------------------------------------------- HTTP
class ApiClient:
    def __init__(self, host, port, user, password, mac, ip):
        self.base = 'http://%s:%d' % (host, port)
        self.user = user
        self.password = password
        self.mac = mac
        self.ip = ip
        self.opener = urllib.request.build_opener(
            urllib.request.HTTPCookieProcessor(http.cookiejar.CookieJar()))

    def _request(self, path, payload=None, method=None, timeout=20):
        data = json.dumps(payload).encode('utf-8') if payload is not None else None
        req = urllib.request.Request(self.base + path, data=data,
                                     headers={'Content-Type': 'application/json'}, method=method)
        with self.opener.open(req, timeout=timeout) as resp:
            return json.loads(resp.read().decode('utf-8'))

    def login(self):
        body = self._request('/login', {
            'username': self.user,
            'password': self.password,
            'auth_mac': self.mac,
            'auth_ip': self.ip,
        }, method='POST')
        if body.get('code') != 0:
            raise RuntimeError('登录 %s 失败：%s' % (self.base, body.get('err_msg', body)))
        return body

    def get(self, path, params=None):
        if params:
            clean = {k: v for k, v in params.items() if v is not None and str(v) != ''}
            if clean:
                path = path + ('&' if '?' in path else '?') + urllib.parse.urlencode(clean)
        try:
            return self._request(path)
        except Exception as exc:  # 单个接口失败不影响其它模块
            print('  [warn] GET %s 失败：%s' % (path, exc), file=sys.stderr)
            return {'code': -1, 'data': [], 'err_msg': str(exc)}


# ---------------------------------------------------------------------------- 字段转换
def _digits(value):
    text = str(value).strip()
    if text.endswith('.0'):
        text = text[:-2]
    return ''.join(ch for ch in text if ch.isdigit())


def ts_to_iso(value, date_only=False):
    """把接口返回的数字时间戳转为 ISO 8601 字符串；空值 / 0 返回空串。"""
    if value is None:
        return ''
    text = str(value).strip()
    if text in ('', '0', 'None', 'False', 'null'):
        return ''
    if 'T' in text or '-' in text:  # 已经是 ISO 文本
        return text
    digits = _digits(text)
    if len(digits) < 8:
        return ''
    y, mo, d = digits[0:4], digits[4:6], digits[6:8]
    if date_only or len(digits) < 14:
        return '%s-%s-%s' % (y, mo, d)
    hh, mm, ss = digits[8:10], digits[10:12], digits[12:14]
    return '%s-%s-%sT%s:%s:%s' % (y, mo, d, hh, mm, ss)


def to_bool(value):
    if isinstance(value, bool):
        return value
    if isinstance(value, (int, float)):
        return value != 0
    return str(value).strip().lower() in ('1', 'true', 'yes', 'y')


def is_secret_field(field):
    key = field['key'].lower()
    return field.get('tableStyle') == 'masked' or 'password' in key or 'passkey' in key


class SchemaMapper:
    """按 omc.json 的字段定义把接口记录映射为 seed 记录。"""

    def __init__(self, config):
        self.modules = config['modules']
        self.issues = []

    def convert_record(self, module_key, raw):
        fields = self.modules[module_key]['schema']['fields']
        out = {}
        for field in fields:
            key = field['key']
            ftype = field.get('type', 'string')
            if field.get('autoFill') == 'primaryKey':
                continue  # 主键由仓储自增分配
            value = raw.get(key)
            if is_secret_field(field):
                out[key] = ''
                continue
            if value is None:
                value = field.get('default', self._fallback(ftype))
            if ftype == 'string':
                if isinstance(value, list):
                    out[key] = ','.join(str(v) for v in value)
                elif isinstance(value, bool):
                    out[key] = '1' if value else '0'
                else:
                    out[key] = str(value)
            elif ftype == 'int':
                try:
                    out[key] = int(float(value))
                except (TypeError, ValueError):
                    out[key] = int(field.get('default', 0) or 0)
            elif ftype == 'double':
                try:
                    out[key] = float(value)
                except (TypeError, ValueError):
                    out[key] = float(field.get('default', 0) or 0)
            elif ftype == 'bool':
                out[key] = to_bool(value)
            elif ftype == 'enum':
                try:
                    number = int(float(value))
                except (TypeError, ValueError):
                    number = int(field.get('default', 0) or 0)
                allowed = {opt['value'] for opt in field.get('options', [])}
                if number not in allowed:
                    self.issues.append('%s.%s 出现未声明的枚举值 %r（原始值 %r）'
                                       % (module_key, key, number, raw.get(key)))
                    number = int(field.get('default', 0) or 0)
                out[key] = number
            elif ftype == 'optionstr':
                out[key] = str(value) if value is not None else ''
            elif ftype == 'datetime':
                out[key] = ts_to_iso(value)
            elif ftype == 'date':
                out[key] = ts_to_iso(value, date_only=True)
            else:
                out[key] = value
        return out

    @staticmethod
    def _fallback(ftype):
        return {'string': '', 'int': 0, 'double': 0.0, 'bool': False,
                'enum': 0, 'optionstr': '', 'datetime': '', 'date': ''}.get(ftype, '')

    def convert_list(self, module_key, rows):
        return [self.convert_record(module_key, row) for row in rows]


# ---------------------------------------------------------------------------- 模块装配
def envelope_rows(payload):
    if not isinstance(payload, dict):
        return []
    rows = payload.get('data')
    return rows if isinstance(rows, list) else []


def role_permission_map(raw):
    mapping = {}
    for row in raw.get('role_permission', []):
        ids = row.get('permission_id')
        if isinstance(ids, list):
            mapping[int(row.get('role_id', 0))] = [int(i) for i in ids]
    return mapping


def with_permission_ids(rows, perm_map, allowed_ids):
    out = []
    for row in rows:
        record = dict(row)
        role_id = int(record.get('id', 0))
        ids = sorted(set(perm_map.get(role_id, [])) & allowed_ids)
        record['permission_ids'] = ','.join(str(i) for i in ids)
        out.append(record)
    return out


def build_module(module_key, raw, config, mapper, samples_dir):
    """返回该站点（或兜底样例）下的模块原始记录列表（尚未按 Schema 转换）。"""
    def rows(name):
        return raw.get(name, [])

    if module_key == 'legacy_acct':
        # 与接口一致：/data/account?cust_id=0 为 legacy 账号
        accounts = rows('account_legacy') or rows('account')
        selected = [r for r in accounts if int(r.get('cust_id', 0) or 0) == 0]
        return selected or accounts
    if module_key == 'indi_acct':
        # 与接口一致：/data/account?cust_id=-1 为 individual 账号
        accounts = rows('account_individual') or rows('account')
        selected = [r for r in accounts if int(r.get('cust_id', 0) or 0) == -1]
        return selected or accounts
    if module_key == 'indi_trader':
        return rows('tradeuser')
    if module_key == 'institution':
        return rows('institution')
    if module_key == 'product':
        return rows('cust')
    if module_key == 'inst_trader':
        return rows('pro_tradeuser')
    if module_key == 'trader_acct_pair':
        return rows('show_pro_tradeuser')
    if module_key == 'order':
        return rows('order')
    if module_key == 'cancel_order':
        return rows('cancel_order')
    if module_key == 'position':
        return rows('position')
    if module_key == 'execution':
        return rows('execution')
    if module_key == 'operator':
        return rows('adminuser')
    if module_key == 'adminuser_role':
        allowed = {p['permission_id'] for p in config['permissions'].get(module_key, [])}
        return with_permission_ids(rows('admin_role'), role_permission_map(raw), allowed)
    if module_key == 'tradeuser_role':
        allowed = {p['permission_id'] for p in config['permissions'].get(module_key, [])}
        return with_permission_ids(rows('trader_role'), role_permission_map(raw), allowed)
    if module_key == 'agreement':
        return rows('agreement')
    if module_key == 'sec_type_info':
        return rows('sec_type_info')
    if module_key == 'sec_info':
        return rows('sec_info')
    if module_key == 'signlog':
        logs = rows('signlog')
        logs = sorted(logs, key=lambda r: int(r.get('sign_time', 0) or 0), reverse=True)
        limit = ROW_LIMITS.get('signlog')
        return logs[:limit] if limit else logs
    if module_key == 'config':
        return rows('config')
    if module_key == 'trade_gateway':
        return rows('trade_gateway')
    if module_key == 'market_gateway':
        return rows('market_gateway')
    return []


def load_sample(samples_dir, filename):
    if not samples_dir:
        return []
    path = os.path.join(samples_dir, filename)
    if not os.path.exists(path):
        return []
    with open(path, 'r', encoding='utf-8') as handle:
        return envelope_rows(json.load(handle))


def augment_with_legacy_samples(result, config, mapper, samples_dir, no_samples=False):
    """把旧工程的大样例追加到实时抓取结果，保留现有近期的测试数据。"""
    if not samples_dir or no_samples:
        return []
    added = []
    for key, filenames in AUGMENT_SAMPLES.items():
        for filename in filenames:
            path = os.path.join(samples_dir, filename)
            if not os.path.exists(path):
                continue
            rows = load_sample(samples_dir, filename)
            if rows:
                converted = mapper.convert_list(key, rows)
                result.setdefault(key, []).extend(converted)
                added.append((key, filename, len(converted)))
            break
    return added


def fetch_host(client, config):
    """抓取一个站点上所有模块相关的原始数据。"""
    client.login()
    today = datetime.date.today().strftime('%Y%m%d')
    raw = {}

    def fetch(name, path, params=None, paged=True):
        query = dict(params or {})
        if paged:
            query.setdefault('offset', 0)
            query.setdefault('limit', 10000)
        payload = client.get(path, query or None)
        raw[name] = envelope_rows(payload)
        suffix = ('?' + urllib.parse.urlencode(query)) if query else ''
        print('  %-52s %5d 条' % (path + suffix, len(raw[name])))

    # 账号按接口固定查询条件分别抓取（legacy: cust_id=0；individual: cust_id=-1）
    fetch('account_legacy', '/data/account', {'cust_id': 0})
    fetch('account_individual', '/data/account', {'cust_id': -1})
    fetch('tradeuser', '/data/tradeuser', {'cust_id': -1})
    fetch('tradeuser_account', '/data/tradeuser_account')
    fetch('institution', '/data/institution')
    fetch('cust', '/data/cust')
    fetch('pro_tradeuser', '/data/pro_tradeuser')
    fetch('show_pro_tradeuser', '/data/show_pro_tradeuser')
    fetch('adminuser', '/data/adminuser')
    fetch('admin_role', '/data/admin_role')
    fetch('trader_role', '/data/trader_role')
    fetch('role_permission', '/data/role_permission', paged=False)
    # 委托 / 撤单 / 成交 / 登录日志必须携带日期范围
    date_params = {'begin_date': '20230101', 'end_date': today}
    for name in ('order', 'cancel_order', 'execution', 'signlog'):
        fetch(name, '/data/' + name, date_params)
    fetch('position', '/data/position')
    fetch('config', '/data/config')
    fetch('sec_type_info', '/data/sec_type_info')
    fetch('agreement', '/data/agreement')
    fetch('trade_gateway', '/gateway/get_tradegateway_info', paged=False)
    fetch('market_gateway', '/gateway/get_marketgateway_info', paged=False)

    # 证券交易规则：按证券代码逐只查询
    sec_rows, seen = [], set()
    for code in SEC_INFO_CODES:
        payload = client.get('/data/sec_info?stock_code=%s' % code)
        for row in envelope_rows(payload):
            key = (row.get('exchange_id'), row.get('security_code'))
            if key not in seen:
                seen.add(key)
                sec_rows.append(row)
    raw['sec_info'] = sec_rows
    print('  %-26s %5d 条' % ('/data/sec_info?stock_code=*', len(sec_rows)))
    return raw


def main():
    parser = argparse.ArgumentParser(description='通过 OMS HTTP 接口生成 omc.seed.json')
    parser.add_argument('--host', action='append', required=True,
                        help='接口站点 IP，可重复指定；第一个为主站点，其余用于补齐空模块')
    parser.add_argument('--port', type=int, default=9999, help='HTTP 端口（默认 9999）')
    parser.add_argument('--user', default='admin', help='登录账号（默认 admin）')
    parser.add_argument('--password', required=True, help='登录密码（不写入任何文件）')
    parser.add_argument('--mac', default='A4-AE-12-F8-FB-3F', help='auth_mac 参数')
    parser.add_argument('--ip', default='127.0.0.1', help='auth_ip 参数')
    parser.add_argument('--config', default=DEFAULT_CONFIG, help='omc.json 路径')
    parser.add_argument('--out', default=DEFAULT_OUT, help='输出 seed 路径')
    parser.add_argument('--samples-dir', default='',
                        help='旧工程 rsc/data 目录：接口为空时用其样例兜底（网关、证券规则）')
    parser.add_argument('--augment-legacy', action='store_true',
                        help='在实时抓取结果之外追加旧工程的大宗委托 / 成交 / 持仓样例，用于分页与性能测试')
    parser.add_argument('--no-samples', action='store_true', help='不使用样例兜底')
    args = parser.parse_args()

    with open(args.config, 'r', encoding='utf-8') as handle:
        config = json.load(handle)
    mapper = SchemaMapper(config)
    module_keys = list(config['modules'].keys())

    result = {key: [] for key in module_keys}
    for index, host in enumerate(args.host):
        print('==> 连接站点 %s:%d' % (host, args.port))
        client = ApiClient(host, args.port, args.user, args.password, args.mac, args.ip)
        try:
            raw = fetch_host(client, config)
        except Exception as exc:
            print('  [warn] 站点 %s 不可用：%s' % (host, exc), file=sys.stderr)
            continue
        for key in module_keys:
            if result[key]:
                continue
            rows = build_module(key, raw, config, mapper, args.samples_dir)
            if rows:
                result[key] = mapper.convert_list(key, rows)
                if index > 0:
                    print('  -> 模块 %s 由站点 %s 补齐 %d 条' % (key, host, len(result[key])))

    # 样例兜底
    samples_dir = '' if args.no_samples else args.samples_dir
    for key, filename in SAMPLE_FALLBACKS.items():
        if result[key]:
            continue
        rows = load_sample(samples_dir, filename)
        if rows:
            result[key] = mapper.convert_list(key, rows)
            print('  -> 模块 %s 使用样例文件 %s 兜底 %d 条' % (key, filename, len(result[key])))

    # 旧工程大样例扩增（保留实时抓取记录在前，旧样例追加在后）
    if args.augment_legacy:
        if not samples_dir:
            print('\n[警告] 已指定 --augment-legacy 但未提供 --samples-dir，跳过大样例扩增')
        else:
            for key, filename, count in augment_with_legacy_samples(
                    result, config, mapper, samples_dir, args.no_samples):
                print('  -> 模块 %s 追加旧样例 %s %d 条' % (key, filename, count))

    # 报告
    print('\n==> 生成结果')
    empty = []
    for key in module_keys:
        count = len(result[key])
        print('  %-20s %5d 条' % (key, count))
        if count == 0:
            empty.append(key)
    if mapper.issues:
        print('\n[枚举不匹配]')
        for issue in sorted(set(mapper.issues)):
            print('  ! ' + issue)
    if empty:
        print('\n[警告] 以下模块没有数据：%s' % ', '.join(empty))

    with open(args.out, 'w', encoding='utf-8') as handle:
        json.dump(result, handle, ensure_ascii=False, indent=2)
        handle.write('\n')
    print('\n已写入 %s（%d 个模块，%d 条记录）'
          % (args.out, len(module_keys), sum(len(v) for v in result.values())))
    return 0


if __name__ == '__main__':
    sys.exit(main())
