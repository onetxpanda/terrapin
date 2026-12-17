#include "stream_output.hpp"

Q_DECLARE_LOGGING_CATEGORY(streamoutput)
Q_LOGGING_CATEGORY(streamoutput, "streamoutput")

StreamOutput::StreamOutput(StreamDestination destination): 
    QObject{nullptr}, 
    m_destination(destination) {}

StreamOutput::~StreamOutput() {}

