import tempfile, unittest, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'qc'))
import server

class Portal(unittest.TestCase):
    def test_local_database(self):
        with tempfile.TemporaryDirectory() as d:
            old = server.DB
            server.DB = Path(d) / 'qc.sqlite3'
            try:
                server.init_db()
                p = {'meta': {'version': '1.0', 'build': 'test', 'region': 'RUUE01', 'platform': 'Dolphin test', 'tester': ''}, 'results': [{'id': 'boot', 'status': 'untested'}]}
                i = server.save(p)
                with server.connect() as db:
                    self.assertEqual(db.execute('SELECT status FROM results WHERE session_id=?', (i,)).fetchone()[0], 'untested')
                p['results'][0]['id'] = 'not-a-case'
                with self.assertRaises(ValueError):
                    server.save(p)
            finally:
                server.DB = old
if __name__=='__main__':
    unittest.main()
