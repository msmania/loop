import random
from io import StringIO
import falcon

WHITESPACES = ' \f\t\v\n\r'
DECODER = 'ascii'

def sanitize(input):
  try:
    s = input.decode(DECODER)
    line = StringIO(s).readline()
  except UnicodeDecodeError:
    line = ''
    pass
  return line.strip(WHITESPACES).encode(DECODER)

class InternalStorage(object):
  def __init__(self):
    self.pairs = set()

  def add(self, s):
    if type(s) == bytes:
      self.pairs.add(s)

  def remove(self, s):
    self.pairs.discard(s)

  def get_one(self):
    return random.sample(self.pairs, 1)[0] if len(self.pairs) > 0 else ''

class GenePoolCollection(object):
  def __init__(self):
    self.db = InternalStorage()

  def on_get(self, req, resp):
    resp.content_type = 'text/plain'
    fetched = self.db.get_one()
    if len(fetched) > 0:
      resp.status = falcon.HTTP_200
      resp.data = fetched
    else:
      resp.status = falcon.HTTP_404

  def on_post(self, req, resp):
    req_acceped = False
    if req.content_length:
      req_sanitized = sanitize(req.stream.read())
      if len(req_sanitized) > 0:
        req_acceped = True
        self.db.add(req_sanitized)
    if req_acceped:
      resp.status = falcon.HTTP_202
      resp.data = req_sanitized
    else:
      resp.status = falcon.HTTP_406
