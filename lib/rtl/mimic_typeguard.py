# typeguard: `@typechecked` gives back what it decorates; the annotations are
# not checked at run time, so TypeCheckError is never raised. The rest of the
# module (check_type, install_import_hook) is missing on purpose: it would say
# "checked" of what nobody looked at.


class TypeCheckError(Exception):
    pass


def typechecked(target=None, **options):
    if target is None:
        return typechecked
    return target
