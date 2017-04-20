import falcon

from loopweb.api.resources import GenePoolCollection

def create_app():
  api = falcon.API()
  pools = GenePoolCollection()
  api.add_route('/pools', pools)
  return api
