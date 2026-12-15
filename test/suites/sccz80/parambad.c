/* A non-constant bound is diagnosed once the name is in scope.
   The name is not in scope inside its own bound. */

int vla_bound(int n, char buf[n]);

int own_bound(char buf[sizeof buf]);
