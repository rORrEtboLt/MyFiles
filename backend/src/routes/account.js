import Boom from '@hapi/boom';
import fs from 'node:fs/promises';
import path from 'node:path';
import { withTransaction } from '../db.js';
import { lockUser } from './sync.js';

// Account deletion (App Store guideline 5.1.1(v), Google Play account deletion policy).
// Deletes the user and, through ON DELETE CASCADE, every folder, document and page row, then the
// user's scan images on disk. Documents already on the user's phones are left alone.
export const accountRoutes = [
  {
    method: 'DELETE',
    path: '/api/account',
    handler: async (request, h) => {
      const { pool, config } = request.server.app;
      const { userId } = request.auth.credentials;
      const deleted = await withTransaction(pool, async (client) => {
        await lockUser(client, userId); // wait for any push or upload in progress
        const { rowCount } = await client.query('DELETE FROM users WHERE id = $1', [userId]);
        return rowCount;
      });
      if (deleted === 0) throw Boom.notFound('Account not found');
      await fs.rm(path.join(config.blobDir, userId), { recursive: true, force: true });
      return h.response().code(204);
    },
  },
];
