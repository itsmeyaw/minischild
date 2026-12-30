import unittest

from update_key import header

PUBLIC = "-----BEGIN PUBLIC KEY-----\nMFkw+abc/\nZm9v==\n-----END PUBLIC KEY-----\n"


class PublicKeyHeader(unittest.TestCase):
    def test_the_key_is_compiled_in(self):
        self.assertIn(
            '"-----BEGIN PUBLIC KEY-----\\n"\n    "MFkw+abc/\\n"\n    "Zm9v==\\n"', header(PUBLIC)
        )

    def test_without_a_key_it_is_empty(self):
        self.assertIn('kUpdatePublicKey[] = "";', header(None))

    def test_a_private_key_is_refused(self):
        private = "-----BEGIN EC PRIVATE KEY-----\nMHcC\n-----END EC PRIVATE KEY-----\n"
        for text in (private, PUBLIC + private, private + PUBLIC):
            with self.assertRaises(ValueError):
                header(text)


if __name__ == "__main__":
    unittest.main()
