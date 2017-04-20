from loopweb.api.resources import sanitize

def test_pools(client):
  # Make sure nothing is returned
  resp = client.simulate_get('/pools')
  assert(resp.status_code == 404)
  assert(len(resp.content) == 0)

  items_to_put = [b'Hello',
                  b'ABC',
                  b'0.0.0.0',
                  b'\x89PNG\r\n\x1a\n\x00\x00\x00\rIHDR\x00\x00\x01\x10',
                  b'first\nsecond',
                  b'\n\n\n',
                  b' \f \t \v stripped \t  ',
                  ]
  items_expected = []

  # Put all items
  for item in items_to_put:
    resp = client.simulate_post('/pools',
                                headers = {'content-type': 'text/plain'},
                                body = item)
    item_sanitized = sanitize(item)
    if len(item_sanitized) > 0:
      assert(resp.status_code == 202)
      assert(len(resp.content) > 0)
      items_expected.append(resp.content)
    else:
      assert(resp.status_code == 406)

  assert(b'stripped' in items_expected)

  # Make sure the returned item is in the array
  for i in range(0, len(items_to_put) * 20):
    resp = client.simulate_get('/pools')
    assert(resp.status_code == 200)
    assert(resp.content in items_expected)
